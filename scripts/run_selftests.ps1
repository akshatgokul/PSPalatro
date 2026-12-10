# In-engine self-test runner: builds the AUTOTEST EBOOT, boots N PPSSPP instances (one shard
# each) in a non-overlapping grid, captures milestone screenshots, waits for every
# selftest_done.txt, then prints a per-suite summary and exits 1 on any FAIL / crash / timeout.
#
# Usage: powershell -File scripts/run_selftests.ps1 [-Instances 4] [-NoBuild] [-TimeoutMin 60]
param(
    [int]$Instances = 4,
    [switch]$NoBuild,
    [int]$TimeoutMin = 60,
    [string]$Assets = "S:\D-drive-backup\Self-Study\DSA-Programming\psp-balatro\PSPalatro\assets",
    [string]$BalatroExe = "S:\D-drive-backup\Self-Study\DSA-Programming\psp-balatro\Balatro.exe",
    [int]$Cols = 2,
    [int]$TileW = 960,
    [int]$TileH = 540
)
$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "ppsspp_common.ps1")
$repo = Split-Path -Parent $PSScriptRoot
$eboot = Join-Path $repo "out\EBOOT_autotest.PBP"
$shots = Join-Path $repo "out\selftest_shots"
$Instances = [math]::Max(1, [math]::Min(4, $Instances))      # RAM: ~0.4 GB per emulator

if (-not $NoBuild) {
    & "C:\Program Files\Git\usr\bin\sh.exe" (Join-Path $PSScriptRoot "build_autotest.sh") $repo
    if ($LASTEXITCODE -ne 0) { Write-Host "BUILD FAILED"; exit 1 }
}
if (-not (Test-Path $eboot)) { throw "EBOOT not found: $eboot (run without -NoBuild)" }
if (Test-Path $shots) { Remove-Item $shots -Recurse -Force }
New-Item -ItemType Directory -Force -Path $shots | Out-Null

# Sampled luminance (every 8th pixel of the client area) for blank / frozen detection.
function Get-Samples($bmp) {
    $s = New-Object System.Collections.Generic.List[double]
    for ($y = 60; $y -lt $bmp.Height - 10; $y += 8) {
        for ($x = 10; $x -lt $bmp.Width - 10; $x += 8) {
            $c = $bmp.GetPixel($x, $y); $s.Add(0.299 * $c.R + 0.587 * $c.G + 0.114 * $c.B)
        }
    }
    return ,$s.ToArray()
}

function Get-StdDev($a) {
    $m = ($a | Measure-Object -Average).Average
    return [math]::Sqrt((($a | ForEach-Object { ($_ - $m) * ($_ - $m) }) | Measure-Object -Average).Average)
}

$inst = @()
for ($i = 0; $i -lt $Instances; $i++) {
    $run = Join-Path $env:TEMP "pspalatro_selftest\s$i"
    # portable PPSSPP copy with its own memstick per shard: the installed one shares (and overwrites) the real SAVEDATA
    $pp = Join-Path $env:TEMP "pspalatro_selftest\pp$i"
    if (Test-Path $pp) { Remove-Item $pp -Recurse -Force }
    Copy-Item "C:\Program Files\PPSSPP" $pp -Recurse -Force
    Remove-Item (Join-Path $pp "installed.txt") -Force -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Force -Path (Join-Path $pp "memstick") | Out-Null
    New-RunFolder $run $eboot $Assets $BalatroExe @{ selftest_shard = $i; selftest_shards = $Instances; speed = 5; audio = "true" }
    $proc = Start-Process (Join-Path $pp "PPSSPPWindows64.exe") -ArgumentList "`"$run\EBOOT.PBP`" --windowed" -PassThru
    $inst += [pscustomobject]@{ Shard = $i; Run = $run; Proc = $proc; Hwnd = [IntPtr]::Zero; Milestone = ""; Start = Get-Date; End = $null; State = "running"
                                X = ($i % $Cols) * $TileW; Y = [math]::Floor($i / $Cols) * $TileH }
    Write-Host ("launched shard {0} pid {1} at {2:HH:mm:ss.fff}" -f $i, $proc.Id, $inst[-1].Start)
}
foreach ($n in $inst) { $n.Hwnd = Set-WindowTile $n.Proc $n.X $n.Y $TileW $TileH }

$flags = @()
$deadline = (Get-Date).AddMinutes($TimeoutMin)
while (@($inst | Where-Object { $_.State -eq "running" }).Count -gt 0) {
    foreach ($n in $inst | Where-Object { $_.State -eq "running" }) {
        if (Test-Path (Join-Path $n.Run "selftest_done.txt")) { $n.State = "done"; $n.End = Get-Date; continue }
        if ($n.Proc.HasExited) { $n.State = "crashed"; $n.End = Get-Date; continue }
        if ((Get-Date) -gt $deadline) { $n.State = "timeout"; $n.End = Get-Date; continue }
        $mf = Join-Path $n.Run "selftest_milestone.txt"
        $m = if (Test-Path $mf) { (Get-Content $mf -Raw -ErrorAction SilentlyContinue) } else { "" }
        if ($m -and $m.Trim() -ne $n.Milestone -and $n.Hwnd -ne [IntPtr]::Zero) {
            $n.Milestone = $m.Trim()
            $name = ($n.Milestone -split " ")[1]
            Start-Sleep -Milliseconds 150
            $a = Get-WindowBitmap $n.Hwnd
            $a.Save((Join-Path $shots "s$($n.Shard)_$name.png"), [System.Drawing.Imaging.ImageFormat]::Png)
            Start-Sleep -Milliseconds 400
            $b = Get-WindowBitmap $n.Hwnd
            $sa = Get-Samples $a; $sb = Get-Samples $b
            $a.Dispose(); $b.Dispose()
            $sd = Get-StdDev $sa
            $diff = 0; for ($k = 0; $k -lt $sa.Length; $k++) { if ([math]::Abs($sa[$k] - $sb[$k]) -gt 2) { $diff++ } }
            $note = "shot s$($n.Shard)_$name stddev {0:N1} changed {1}/{2}" -f $sd, $diff, $sa.Length
            if ($sd -lt 4) { $flags += "BLANK  $note" }
            elseif ($diff -eq 0) { $flags += "FROZEN $note" }
            Write-Host $note
        }
    }
    Start-Sleep -Milliseconds 250
}
foreach ($n in $inst) { if (-not $n.Proc.HasExited) { Stop-Process -Id $n.Proc.Id -Force -ErrorAction SilentlyContinue } }

# ---- aggregate ----
$suites = [ordered]@{}
$fails = @()
$bad = $false
Write-Host ""
foreach ($n in $inst) {
    $log = Join-Path $n.Run "selftest.log"
    $lines = if (Test-Path $log) { @(Get-Content $log) } else { @() }
    foreach ($l in $lines) {
        if ($l -notmatch '^(PASS|FAIL) ([^/ ]+)/') { continue }
        if (-not $suites.Contains($matches[2])) { $suites[$matches[2]] = @(0, 0) }
        if ($matches[1] -eq "PASS") { $suites[$matches[2]][0]++ } else { $suites[$matches[2]][1]++; $fails += "s$($n.Shard) $l" }
    }
    if (-not $n.End) { $n.End = Get-Date }; $secs = [int]($n.End - $n.Start).TotalSeconds
    $done = Join-Path $n.Run "selftest_done.txt"
    $info = if (Test-Path $done) { (Get-Content $done -Raw).Trim() } else { "" }
    if ($n.State -ne "done") {
        $bad = $true
        $prog = Join-Path $n.Run "selftest_progress.txt"
        $info = "last case: " + $(if (Test-Path $prog) { (Get-Content $prog -Raw).Trim() } else { "none" })
    }
    Write-Host ("shard {0} pid {1} {2,-8} {3,5}s  {4:HH:mm:ss}-{5:HH:mm:ss}  {6}" -f $n.Shard, $n.Proc.Id, $n.State, $secs, $n.Start, $n.End, $info)
}
$wall = [int](($inst | ForEach-Object { $_.End } | Measure-Object -Maximum).Maximum - ($inst | ForEach-Object { $_.Start } | Measure-Object -Minimum).Minimum).TotalSeconds
$sum = ($inst | ForEach-Object { ($_.End - $_.Start).TotalSeconds } | Measure-Object -Sum).Sum
Write-Host ("wall {0}s vs sum of instance times {1}s" -f $wall, [int]$sum)
Write-Host ""
Write-Host ("{0,-10} {1,6} {2,6}" -f "suite", "PASS", "FAIL")
$tp = 0; $tf = 0
foreach ($k in $suites.Keys) { Write-Host ("{0,-10} {1,6} {2,6}" -f $k, $suites[$k][0], $suites[$k][1]); $tp += $suites[$k][0]; $tf += $suites[$k][1] }
Write-Host ("{0,-10} {1,6} {2,6}" -f "TOTAL", $tp, $tf)
if ($fails.Count) { Write-Host ""; $fails | ForEach-Object { Write-Host $_ } }
if ($flags.Count) { Write-Host ""; $flags | ForEach-Object { Write-Host $_ } }
Write-Host "screenshots: $shots"
if ($bad -or $tf -gt 0) { exit 1 }
exit 0

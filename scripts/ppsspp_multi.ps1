# Multi-instance PPSSPP harness: boots N scenarios in parallel, each in its own run folder
# and window tile, drives them with timed key presses posted straight to each window
# (no focus needed) and saves a screenshot per "shot" step.
#
# Usage: powershell -File scripts/ppsspp_multi.ps1 -Scenarios scenarios.json [-Eboot path] [-Out dir]
# Scenario file: [ { "name": "a", "settings": {"deck":"3","stake":"2"},
#                    "autoplay": ["60 4 cross", "120 4 down+cross"],
#                    "steps": [ {"t":15,"shot":"title"}, {"t":30,"shot":"after"} ] } ]
# "autoplay" lines go to autoplay.txt in the instance folder; they only work with an EBOOT built by
# scripts/build_autoplay.sh (-Eboot out/EBOOT_autoplay.PBP): "<start_frame> <hold_frames> <buttons>",
# buttons = cross circle square triangle l r up down left right start select joined by "+".
# PPSSPP ignores posted window messages, so keys cannot be sent without focus; autoplay is the way.
# Steps: "shot" saves a window capture; "key" (z x a s q w up down left right enter space) uses
# focus-free PostMessage and is kept only for completeness (it has no effect on PPSSPP).
param(
    [Parameter(Mandatory=$true)][string]$Scenarios,
    [string]$Eboot = "S:\D-drive-backup\Self-Study\DSA-Programming\psp-balatro\PSPalatro\EBOOT.PBP",
    [string]$Assets = "S:\D-drive-backup\Self-Study\DSA-Programming\psp-balatro\PSPalatro\assets",
    [string]$BalatroExe = "S:\D-drive-backup\Self-Study\DSA-Programming\psp-balatro\Balatro.exe",
    [string]$Out = (Join-Path $env:TEMP "ppsspp_multi_out"),
    [int]$Cols = 2,
    [int]$TileW = 960,
    [int]$TileH = 540,
    [int]$StaggerSec = 6
)
$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "ppsspp_common.ps1")
$ppsspp = $PpssppExe
if (-not (Test-Path $ppsspp)) { throw "PPSSPP not found at $ppsspp" }
if (-not (Test-Path $Eboot)) { throw "EBOOT not found: $Eboot" }

$VK = @{ z=0x5A; x=0x58; a=0x41; s=0x53; q=0x51; w=0x57; up=0x26; down=0x28; left=0x25; right=0x27; enter=0x0D; space=0x20 }

function Send-Key($hwnd, $name, $holdMs) {
    $vk = [uint32]$VK[$name]
    $sc = [WM]::MapVirtualKey($vk, 0)
    $down = [IntPtr](1 -bor ($sc -shl 16))
    $up = [IntPtr](1 -bor ($sc -shl 16) -bor (1 -shl 30) -bor (1 -shl 31))
    [WM]::PostMessage($hwnd, 0x100, [IntPtr]$vk, $down) | Out-Null
    Start-Sleep -Milliseconds $holdMs
    [WM]::PostMessage($hwnd, 0x101, [IntPtr]$vk, $up) | Out-Null
}

New-Item -ItemType Directory -Force -Path $Out | Out-Null

$list = Get-Content $Scenarios -Raw | ConvertFrom-Json
$inst = @()
$i = 0
foreach ($sc in $list) {
    $run = Join-Path $env:TEMP ("pspalatro_multi\" + $sc.name)
    $settings = @{}
    if ($sc.settings) { foreach ($p in $sc.settings.PSObject.Properties) { $settings[$p.Name] = $p.Value } }
    New-RunFolder $run $Eboot $Assets $BalatroExe $settings
    if ($sc.autoplay) { Set-Content (Join-Path $run "autoplay.txt") $sc.autoplay }
    $col = $i % $Cols; $row = [math]::Floor($i / $Cols)
    $proc = Start-Process $ppsspp -ArgumentList "`"$run\EBOOT.PBP`" --windowed" -PassThru
    $inst += [pscustomobject]@{ Name = $sc.name; Proc = $proc; Steps = @($sc.steps | Sort-Object t); Next = 0; Hwnd = [IntPtr]::Zero
                                X = $col * $TileW; Y = $row * $TileH; Start = $null }
    Write-Host "launched $($sc.name) pid $($proc.Id)"
    $i++
    Start-Sleep -Seconds $StaggerSec
}

# Place windows in a non-overlapping grid (no focus changes, so captures stay clean).
foreach ($n in $inst) {
    $n.Hwnd = Set-WindowTile $n.Proc $n.X $n.Y $TileW $TileH
    if ($n.Hwnd -eq [IntPtr]::Zero) { Write-Host "no window for $($n.Name)"; continue }
    $n.Start = Get-Date
}

# Run the timed steps for all instances concurrently (t = seconds since that window was placed).
$deadline = (Get-Date).AddMinutes(30)
while ((Get-Date) -lt $deadline) {
    $pending = 0
    foreach ($n in $inst) {
        if ($n.Hwnd -eq [IntPtr]::Zero -or $n.Proc.HasExited) { continue }
        $t = ((Get-Date) - $n.Start).TotalSeconds
        while ($n.Next -lt $n.Steps.Count -and $n.Steps[$n.Next].t -le $t) {
            $s = $n.Steps[$n.Next]; $n.Next++
            if ($s.key) { $hold = 120; if ($s.hold) { $hold = [int]$s.hold }; Send-Key $n.Hwnd $s.key $hold }
            if ($s.shot) { Save-Shot $n.Hwnd (Join-Path $Out "$($n.Name)_$($s.shot).png"); Write-Host "shot $($n.Name)/$($s.shot) at t=$([int]$t)" }
        }
        if ($n.Next -lt $n.Steps.Count) { $pending++ }
    }
    if ($pending -eq 0) { break }
    Start-Sleep -Milliseconds 200
}

foreach ($n in $inst) { if (-not $n.Proc.HasExited) { Stop-Process -Id $n.Proc.Id -Force -ErrorAction SilentlyContinue } }
Write-Host "done; screenshots in $Out"

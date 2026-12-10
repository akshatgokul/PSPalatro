# Long-boot PPSSPP smoke: the first boot scans the 55 MB Balatro.exe byte by
# byte on the PSP CPU, so loading takes minutes under emulation. Watch the
# screen for up to 10 minutes and report when the game background appears.
$ErrorActionPreference = "Stop"

$repo = "D:\Self-Study\DSA-Programming\psp-balatro\PSPalatro"
$ppsspp = "C:\Program Files\PPSSPP\PPSSPPWindows64.exe"
$run = Join-Path $env:TEMP "pspalatro_smoke"
$shots = Join-Path $env:TEMP "smoke_long"
New-Item -ItemType Directory -Force -Path $shots | Out-Null

# fresh run folder contents (the game needs editions.png on disk!)
Copy-Item (Join-Path $repo "assets\editions.png") $run -Force
Copy-Item (Join-Path $repo "assets\settings.ini") $run -Force

# audio=false avoids decoding music1.ogg on the emulated CPU (long)
(Get-Content (Join-Path $run "settings.ini")) -replace "audio = true", "audio = false" | Set-Content (Join-Path $run "settings.ini")

Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
public class W3 {
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT rect);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
    public struct RECT { public int Left, Top, Right, Bottom; }
}
"@

$proc = Start-Process $ppsspp -ArgumentList "`"$run\EBOOT.PBP`" --windowed" -PassThru
Write-Host "launched (pid $($proc.Id))"
$hwnd = 0

function Cap($path) {
    $rect = New-Object W3+RECT
    [W3]::GetWindowRect($hwnd, [ref]$rect) | Out-Null
    $w = $rect.Right - $rect.Left; $h = $rect.Bottom - $rect.Top
    $bmp = New-Object System.Drawing.Bitmap $w, $h
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.CopyFromScreen($rect.Left, $rect.Top, 0, 0, (New-Object System.Drawing.Size $w, $h))
    $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose(); $bmp.Dispose()
    $bmp2 = New-Object System.Drawing.Bitmap $path
    $black = 0; $olive = 0; $bright = 0; $n = 0
    for ($x = 0; $x -lt $bmp2.Width; $x += 6) {
        for ($y = 0; $y -lt $bmp2.Height; $y += 6) {
            $c = $bmp2.GetPixel($x, $y); $n++
            if ($c.R -lt 24 -and $c.G -lt 24 -and $c.B -lt 24) { $black++ }
            if ($c.R -gt 96 -and $c.R -lt 176 -and $c.G -gt 64 -and $c.G -lt 136 -and $c.B -lt 48) { $olive++ }
            if ($c.R -gt 180 -and $c.G -gt 180 -and $c.B -gt 180) { $bright++ }
        }
    }
    $bmp2.Dispose()
    return @{ black = $black / $n; olive = $olive / $n; bright = $bright / $n }
}

for ($i = 1; $i -le 10; $i++) {
    Start-Sleep -Seconds 60
    if ($proc.HasExited) { Write-Host "PROCESS EXITED at minute $i"; exit 1 }
    if ($hwnd -eq 0) { $hwnd = (Get-Process -Id $proc.Id).MainWindowHandle }
    if ($hwnd -ne 0) {
        [W3]::SetForegroundWindow($hwnd) | Out-Null
        Start-Sleep -Milliseconds 400
        $s = Cap (Join-Path $shots "m$i.png")
        Write-Host ("minute {0}: {1:P1} black  {2:P1} olive  {3:P1} bright" -f $i, $s.black, $s.olive, $s.bright)
        if ($s.olive -gt 0.10) { Write-Host "GAME BACKGROUND VISIBLE - booted to blind select"; break }
    }
}

Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
Write-Host "done"

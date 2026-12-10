# PPSSPP smoke test for PSPalatro:
#  1. prepare a run folder (EBOOT.PBP + settings.ini + Balatro.exe)
#  2. boot the game headless-ish (windowed), wait, verify the process stays alive
#  3. capture a screenshot of the window as evidence
#  4. stop the emulator
$ErrorActionPreference = "Stop"

$repo = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)   # repo root (script in scripts/)
$ppsspp = "C:\Program Files\PPSSPP\PPSSPPWindows64.exe"
if (-not (Test-Path $ppsspp)) { Write-Error "PPSSPP not found at $ppsspp" }

$run = Join-Path $env:TEMP "pspalatro_smoke"
New-Item -ItemType Directory -Force -Path $run | Out-Null

Copy-Item (Join-Path $repo "EBOOT.PBP") $run -Force
Copy-Item (Join-Path $repo "assets\settings.ini") $run -Force
Copy-Item (Join-Path $repo "assets\editions.png") $run -Force
Copy-Item "D:\Self-Study\DSA-Programming\psp-balatro\Balatro.exe" $run -Force

Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
public class Win32 {
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT rect);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
    public struct RECT { public int Left, Top, Right, Bottom; }
}
"@

$proc = Start-Process $ppsspp -ArgumentList "`"$run\EBOOT.PBP`" --windowed" -PassThru
Write-Host "launched PPSSPP (pid $($proc.Id)); waiting for boot + blind select..."

Start-Sleep -Seconds 45

$alive = -not $proc.HasExited
Write-Host "process alive after 45s: $alive"

$shot = Join-Path $repo "ppsspp_smoke.png"
$hwnd = (Get-Process -Id $proc.Id).MainWindowHandle
if ($hwnd -ne 0) {
    [Win32]::SetForegroundWindow($hwnd) | Out-Null
    Start-Sleep -Seconds 1
    $rect = New-Object Win32+RECT
    [Win32]::GetWindowRect($hwnd, [ref]$rect) | Out-Null
    $w = $rect.Right - $rect.Left; $h = $rect.Bottom - $rect.Top
    if ($w -gt 0 -and $h -gt 0) {
        $bmp = New-Object System.Drawing.Bitmap $w, $h
        $gfx = [System.Drawing.Graphics]::FromImage($bmp)
        $gfx.CopyFromScreen($rect.Left, $rect.Top, 0, 0, (New-Object System.Drawing.Size $w, $h))
        $bmp.Save($shot, [System.Drawing.Imaging.ImageFormat]::Png)
        $gfx.Dispose(); $bmp.Dispose()
        Write-Host "screenshot saved: $shot"
    }
} else {
    Write-Host "no main window handle found"
}

Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
if ($alive) { Write-Host "SMOKE OK: game booted and stayed alive" } else { Write-Host "SMOKE FAILED: process exited"; exit 1 }

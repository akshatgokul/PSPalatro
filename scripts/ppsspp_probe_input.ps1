# Probe PPSSPP input processing: does ESC open the emulator pause menu?
# (emulator-level input, independent of the game's own input handling)
$ErrorActionPreference = "Stop"
$run = Join-Path $env:TEMP "pspalatro_smoke"
$shots = Join-Path $env:TEMP "smoke_drive"

Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
public class W5 {
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT rect);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    public struct RECT { public int Left, Top, Right, Bottom; }
    public class K {
        [DllImport("user32.dll")] public static extern void keybd_event(byte bVk, byte bScan, uint dwFlags, UIntPtr dwExtraInfo);
        public const uint KEYEVENTF_KEYUP = 0x0002;
        public static void Tap(byte vk, int holdMs) {
            keybd_event(vk, 0, 0, UIntPtr.Zero);
            System.Threading.Thread.Sleep(holdMs);
            keybd_event(vk, 0, KEYEVENTF_KEYUP, UIntPtr.Zero);
        }
    }
}
"@

function Cap($path, $hwnd) {
    $rect = New-Object W5+RECT
    [W5]::GetWindowRect($hwnd, [ref]$rect) | Out-Null
    $w = $rect.Right - $rect.Left; $h = $rect.Bottom - $rect.Top
    $bmp = New-Object System.Drawing.Bitmap $w, $h
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.CopyFromScreen($rect.Left, $rect.Top, 0, 0, (New-Object System.Drawing.Size $w, $h))
    $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose(); $bmp.Dispose()
}

function Get-ScreenDiff($a, $b) {
    $ba = New-Object System.Drawing.Bitmap $a
    $bb = New-Object System.Drawing.Bitmap $b
    $d = 0; $n = 0
    for ($x = 0; $x -lt [Math]::Min($ba.Width,$bb.Width); $x += 5) {
        for ($y = 0; $y -lt [Math]::Min($ba.Height,$bb.Height); $y += 5) {
            $ca = $ba.GetPixel($x,$y); $cb = $bb.GetPixel($x,$y)
            if ([Math]::Abs($ca.R-$cb.R) -gt 24 -or [Math]::Abs($ca.G-$cb.G) -gt 24 -or [Math]::Abs($ca.B-$cb.B) -gt 24) { $d++ }
            $n++
        }
    }
    $ba.Dispose(); $bb.Dispose()
    return [math]::Round(100*$d/$n, 2)
}

$proc = Start-Process "C:\Program Files\PPSSPP\PPSSPPWindows64.exe" -ArgumentList "`"$run\EBOOT.PBP`" --windowed" -PassThru
Write-Host "booting..."
Start-Sleep -Seconds 100
$hwnd = (Get-Process -Id $proc.Id).MainWindowHandle
[W5]::SetForegroundWindow($hwnd) | Out-Null
Start-Sleep -Seconds 1
$fg = [W5]::GetForegroundWindow()
Write-Host "foreground is PPSSPP window: $($fg -eq $hwnd)"

Cap "$shots\probe_pre.png" $hwnd

# ESC = PPSSPP pause menu (emulator-level)
[W5+K]::Tap(0x1B, 100)
Start-Sleep -Seconds 3
Cap "$shots\probe_esc.png" $hwnd
$escChange = Get-ScreenDiff "$shots\probe_pre.png" "$shots\probe_esc.png"
Write-Host "ESC pause-menu change: $escChange%"

if ($escChange -lt 5) {
    # foreground may not have taken; retry once harder
    [W5]::SetForegroundWindow($hwnd) | Out-Null
    Start-Sleep -Seconds 1
    [W5+K]::Tap(0x1B, 100)
    Start-Sleep -Seconds 3
    Cap "$shots\probe_esc2.png" $hwnd
    $escChange = Get-ScreenDiff "$shots\probe_pre.png" "$shots\probe_esc2.png"
    Write-Host "ESC retry change: $escChange%"
}

# close the pause menu if it opened, then try game input (Z = Cross)
[W5+K]::Tap(0x1B, 100)
Start-Sleep -Seconds 3
Cap "$shots\probe_back.png" $hwnd
Write-Host "after closing pause: $((Get-ScreenDiff "$shots\probe_pre.png" "$shots\probe_back.png"))% (should be ~0)"

[W5+K]::Tap(0x5A, 150)
Start-Sleep -Seconds 6
Cap "$shots\probe_z.png" $hwnd
$zChange = Get-ScreenDiff "$shots\probe_pre.png" "$shots\probe_z.png"
Write-Host "Z (Cross) change: $zChange%"

Copy-Item "$shots\probe_z.png" "D:\Self-Study\DSA-Programming\psp-balatro\PSPalatro\ppsspp_smoke.png" -Force
Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
Write-Host "done"

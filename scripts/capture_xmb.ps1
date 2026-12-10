# Boots the current EBOOT in PPSSPP, drives it with focused key presses and captures only the
# game's client area (no window chrome) at several points. Used to make the XMB icon/background.
# Usage: powershell -File scripts/capture_xmb.ps1 [-Out dir]
param([string]$Out = (Join-Path $env:TEMP "xmb_caps"))
$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$ppsspp = "C:\Program Files\PPSSPP\PPSSPPWindows64.exe"
$run = Join-Path $env:TEMP "pspalatro_xmb"
if (Test-Path $run) { Remove-Item $run -Recurse -Force }
New-Item -ItemType Directory -Force -Path $run, $Out | Out-Null
Copy-Item (Join-Path $repo "EBOOT.PBP") $run -Force
Copy-Item (Join-Path $repo "assets\settings.ini") $run -Force
Copy-Item (Join-Path $repo "assets\editions.png") $run -Force
$exe = Join-Path (Split-Path -Parent $repo) "Balatro.exe"
Copy-Item $exe $run -Force

# deterministic run, plenty of money/hands so the hand screen looks lived-in
(Get-Content (Join-Path $run "settings.ini")) -replace '^seed = .*', 'seed = AKSHAT' -replace '^audio = .*', 'audio = false' | Set-Content (Join-Path $run "settings.ini")

Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
public class XW {
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref POINT p);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte sc, uint flags, UIntPtr extra);
    public struct RECT { public int Left, Top, Right, Bottom; }
    public struct POINT { public int X, Y; }
    public static void Tap(byte vk, int holdMs) {
        keybd_event(vk, 0, 0, UIntPtr.Zero);
        System.Threading.Thread.Sleep(holdMs);
        keybd_event(vk, 0, 2, UIntPtr.Zero);
    }
}
"@
function Cap($name) {
    $r = New-Object XW+RECT
    [XW]::GetClientRect($script:hwnd, [ref]$r) | Out-Null
    $p = New-Object XW+POINT
    [XW]::ClientToScreen($script:hwnd, [ref]$p) | Out-Null
    $w = $r.Right - $r.Left; $h = $r.Bottom - $r.Top
    $bmp = New-Object System.Drawing.Bitmap $w, $h
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.CopyFromScreen($p.X, $p.Y, 0, 0, (New-Object System.Drawing.Size $w, $h))
    $bmp.Save((Join-Path $Out "$name.png"), [System.Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose(); $bmp.Dispose()
    Write-Host "captured $name ($w x $h)"
}
function Press($key, $wait) {
    [XW]::SetForegroundWindow($script:hwnd) | Out-Null
    Start-Sleep -Milliseconds 300
    [XW]::Tap([byte]$key, 150)
    Start-Sleep -Seconds $wait
}
# PPSSPP default keys: Cross = Z (0x5A)
$proc = Start-Process $ppsspp -ArgumentList "`"$run\EBOOT.PBP`" --windowed" -PassThru
Start-Sleep -Seconds 40
$script:hwnd = (Get-Process -Id $proc.Id).MainWindowHandle
[XW]::SetForegroundWindow($script:hwnd) | Out-Null
Start-Sleep -Seconds 2
Cap "title"
Press 0x5A 2    # Play
Cap "play"
Press 0x5A 3    # New Run
Cap "newrun"
Press 0x5A 12   # Start Run -> blind select
Cap "blind_select"
Press 0x5A 14   # select the blind -> deal
Cap "round"
Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
Write-Host "done: $Out"

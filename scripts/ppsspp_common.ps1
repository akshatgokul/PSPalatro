# Shared PPSSPP harness helpers (dot-sourced by ppsspp_multi.ps1 and run_selftests.ps1).
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
public class WM {
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int cx, int cy, uint flags);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern uint MapVirtualKey(uint code, uint type);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint flags);
    public struct RECT { public int Left, Top, Right, Bottom; }
}
"@

$PpssppExe = "C:\Program Files\PPSSPP\PPSSPPWindows64.exe"

# Window capture as a bitmap (the caller disposes it). Uses PrintWindow(PW_RENDERFULLCONTENT)
# so captures stay isolated to this window even when another window overlaps on the desktop.
function Get-WindowBitmap($hwnd) {
    $r = New-Object WM+RECT
    [WM]::GetWindowRect($hwnd, [ref]$r) | Out-Null
    $w = $r.Right - $r.Left; $h = $r.Bottom - $r.Top
    $bmp = New-Object System.Drawing.Bitmap $w, $h
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $hdc = $g.GetHdc()
    $ok = [WM]::PrintWindow($hwnd, $hdc, 2)
    $g.ReleaseHdc($hdc)
    if (-not $ok) {
        $g.CopyFromScreen($r.Left, $r.Top, 0, 0, (New-Object System.Drawing.Size $w, $h))
    }
    $g.Dispose()
    return $bmp
}

function Save-Shot($hwnd, $path) {
    $bmp = Get-WindowBitmap $hwnd
    $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
}

# One run folder per instance: EBOOT.PBP (whatever the source is called), assets, the archive
# hardlinked from a cache on the same volume, settings.ini with overrides.
function New-RunFolder($run, $eboot, $assets, $balatroExe, $settings) {
    $cache = Join-Path $env:TEMP "pspalatro_multi_cache"
    New-Item -ItemType Directory -Force -Path $cache | Out-Null
    if (-not (Test-Path (Join-Path $cache "Balatro.exe"))) { Copy-Item $balatroExe $cache -Force }
    if (Test-Path $run) { Remove-Item $run -Recurse -Force }
    New-Item -ItemType Directory -Force -Path $run | Out-Null
    Copy-Item $eboot (Join-Path $run "EBOOT.PBP") -Force
    Copy-Item (Join-Path $assets "editions.png") $run -Force
    New-Item -ItemType HardLink -Path (Join-Path $run "Balatro.exe") -Target (Join-Path $cache "Balatro.exe") | Out-Null
    $ini = Get-Content (Join-Path $assets "settings.ini")
    if ($settings) {
        foreach ($p in $settings.GetEnumerator()) {
            $found = $false
            $ini = $ini | ForEach-Object { if ($_ -match ("^" + [regex]::Escape($p.Name) + "\s*=")) { $found = $true; "$($p.Name) = $($p.Value)" } else { $_ } }
            if (-not $found) { $ini += "$($p.Name) = $($p.Value)" }
        }
    }
    Set-Content (Join-Path $run "settings.ini") $ini
}

# Wait for the emulator window and move it to its tile without activating it.
function Set-WindowTile($proc, $x, $y, $w, $h) {
    for ($k = 0; $k -lt 60; $k++) {
        $proc.Refresh()
        if ($proc.MainWindowHandle -ne [IntPtr]::Zero) { break }
        Start-Sleep -Milliseconds 500
    }
    if ($proc.MainWindowHandle -eq [IntPtr]::Zero) { return [IntPtr]::Zero }
    [WM]::SetWindowPos($proc.MainWindowHandle, [IntPtr]::Zero, $x, $y, $w, $h, 0x0010) | Out-Null   # SWP_NOACTIVATE
    return $proc.MainWindowHandle
}

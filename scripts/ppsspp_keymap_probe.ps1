# Key-mapping probe: capture diffs for arrow + face-button candidates.
# If arrows move the blind-select highlight, the game input path works and we
# just need the right face-button key.
$ErrorActionPreference = "Stop"
$run = Join-Path $env:TEMP "pspalatro_smoke"
$shots = Join-Path $env:TEMP "smoke_keys"
New-Item -ItemType Directory -Force -Path $shots | Out-Null

Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
public class W8 {
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT rect);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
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

function Cap($path) {
    $rect = New-Object W8+RECT
    [W8]::GetWindowRect($script:hwnd, [ref]$rect) | Out-Null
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
Start-Sleep -Seconds 110
$script:hwnd = (Get-Process -Id $proc.Id).MainWindowHandle
[W8]::SetForegroundWindow($script:hwnd) | Out-Null
Start-Sleep -Seconds 1
Cap "$shots\pre.png"

$keys = @(
    @{n="RIGHT"; vk=0x27}, @{n="LEFT"; vk=0x25}, @{n="UP"; vk=0x26}, @{n="DOWN"; vk=0x28},
    @{n="Z"; vk=0x5A}, @{n="X"; vk=0x58}, @{n="S"; vk=0x53}, @{n="A"; vk=0x41},
    @{n="W"; vk=0x57}, @{n="Q"; vk=0x51}, @{n="E"; vk=0x45}, @{n="D"; vk=0x44},
    @{n="K"; vk=0x4B}, @{n="L"; vk=0x4C}, @{n="I"; vk=0x49}, @{n="J"; vk=0x4A},
    @{n="ENTER"; vk=0x0D}, @{n="SPACE"; vk=0x20}, @{n="RSHIFT"; vk=0xA1}
)

$results = @()
foreach ($key in $keys) {
    [W8]::SetForegroundWindow($script:hwnd) | Out-Null
    Start-Sleep -Milliseconds 300
    [W8+K]::Tap([byte]$key.vk, 180)
    Start-Sleep -Seconds 3
    Cap "$shots\k_$($key.n).png"
    $change = Get-ScreenDiff "$shots\pre.png" "$shots\k_$($key.n).png"
    $results += "$($key.n): $change%"
    Write-Host "$($key.n): $change%"
}

Write-Host "`nsummary:"
$results | ForEach-Object { Write-Host "  $_" }
Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue

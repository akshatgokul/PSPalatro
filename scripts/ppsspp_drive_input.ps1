# Drive one interactive step: boot the game, then find the keyboard key that
# acts as CROSS (select the highlighted Small Blind) by trying candidates and
# measuring the resulting screen change. A large change = the game moved from
# blind select into the round (hand drawn).
$ErrorActionPreference = "Stop"

$run = Join-Path $env:TEMP "pspalatro_smoke"
$ppsspp = "C:\Program Files\PPSSPP\PPSSPPWindows64.exe"
$shots = Join-Path $env:TEMP "smoke_drive"
New-Item -ItemType Directory -Force -Path $shots | Out-Null

Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
public class W4 {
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
    $rect = New-Object W4+RECT
    [W4]::GetWindowRect($script:hwnd, [ref]$rect) | Out-Null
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

$proc = Start-Process $ppsspp -ArgumentList "`"$run\EBOOT.PBP`" --windowed" -PassThru
Write-Host "booting (pid $($proc.Id))..."
Start-Sleep -Seconds 100

$script:hwnd = (Get-Process -Id $proc.Id).MainWindowHandle
[W4]::SetForegroundWindow($script:hwnd) | Out-Null
Start-Sleep -Seconds 1
Cap "$shots\pre.png"
Write-Host "pre-state captured (blind select)"

$sh = New-Object -ComObject WScript.Shell
# PPSSPP default keyboard: Cross='Z' Circle='X' Square='A' Triangle='S' D-pad=arrows
foreach ($key in @( @{name="z"; vk=0x5A}, @{name="x"; vk=0x58}, @{name="s"; vk=0x53}, @{name="a"; vk=0x41} )) {
    [W4]::SetForegroundWindow($script:hwnd) | Out-Null
    Start-Sleep -Milliseconds 400
    [W4+K]::Tap([byte]$key.vk, 150)
    Write-Host "tapped key: $($key.name)"
    Start-Sleep -Seconds 5
    Cap "$shots\after_$($key.name).png"
    $change = Get-ScreenDiff "$shots\pre.png" "$shots\after_$($key.name).png"
    Write-Host "  screen change: $change%"
    if ($change -gt 20) {
        Write-Host "*** KEY '$key' IS CROSS: game advanced past blind select ***"
        break
    }
}

Start-Sleep -Seconds 3
Cap "$shots\final.png"
Copy-Item "$shots\final.png" "D:\Self-Study\DSA-Programming\psp-balatro\PSPalatro\ppsspp_smoke.png" -Force
Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
Write-Host "done (screenshots in $shots)"

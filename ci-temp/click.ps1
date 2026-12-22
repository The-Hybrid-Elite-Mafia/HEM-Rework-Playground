$ErrorActionPreference = 'Stop'
$exe = (Resolve-Path "build-app\Release\HEM Rework Playground.exe").Path
$set = Join-Path $env:APPDATA 'Hybrid Elite Mafia\Rework Playground'
New-Item -ItemType Directory -Force $set, shots | Out-Null
$out = (Resolve-Path shots).Path
Add-Type @'
using System; using System.Runtime.InteropServices;
public class W { public struct R { public int l, t, r, b; } public struct P { public int x, y; }
[DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out R r);
[DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref P p);
[DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
[DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr h, int x, int y, int w, int hh, bool r);
[DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
[DllImport("user32.dll")] public static extern void mouse_event(uint f, uint x, uint y, uint d, UIntPtr e);
[DllImport("user32.dll")] public static extern bool SetProcessDPIAware(); }
'@
[W]::SetProcessDPIAware() | Out-Null
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
function Shot($n) { $b = [Windows.Forms.Screen]::PrimaryScreen.Bounds; $i = New-Object Drawing.Bitmap $b.Width, $b.Height; $g = [Drawing.Graphics]::FromImage($i); $g.CopyFromScreen(0, 0, 0, 0, $i.Size); $i.Save((Join-Path (Resolve-Path shots) "$n.png")); $g.Dispose() }

function Note($t) { Write-Host "::notice title=mp3::$t" }
function Click($fx, $fy) { [W]::SetCursorPos([int]($o.x + $fx * $r.r), [int]($o.y + $fy * $r.b)) | Out-Null; Start-Sleep -Milliseconds 400; [W]::mouse_event(2, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 200; [W]::mouse_event(4, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 900 }
function Launch($rate) {
  $script:dir = "$out\r$rate"; New-Item -ItemType Directory -Force $dir | Out-Null
  @{ exportFolder = $dir; exportName = "r$rate"; exportRate = "$rate"; exportBits = '0' } | ConvertTo-Json | Set-Content "$set\settings.json"
  $script:p = Start-Process $exe -ArgumentList '--offline', '--tab', '3', '--stems', 'demo-stems' -PassThru
  Start-Sleep 10; $p.Refresh(); $h = $p.MainWindowHandle; $s = [Windows.Forms.Screen]::PrimaryScreen.WorkingArea
  [W]::MoveWindow($h, 0, 0, $s.Width, $s.Height, $true) | Out-Null; [W]::SetForegroundWindow($h) | Out-Null; Start-Sleep 3
  $script:r = New-Object W+R; [W]::GetClientRect($h, [ref]$script:r) | Out-Null; $script:o = New-Object W+P; [W]::ClientToScreen($h, [ref]$script:o) | Out-Null
}
function WaitFile($n) { $last = -1
  for ($i = 0; $i -lt 20; $i++) { Start-Sleep 2; if (Test-Path "$dir\$n") { $z = (Get-Item "$dir\$n").Length; if ($z -gt 0 -and $z -eq $last) { Note "$dir $n written, $z bytes"; return }; $last = $z } }
  Note "$dir $n MISSING" }
foreach ($rate in 0, 2) {
  Launch $rate
  Click 0.75 0.8127; WaitFile "Untitled Song - master.wav"; Start-Sleep 2
  Click 0.844 0.8127; WaitFile "Untitled Song - master.mp3"; Start-Sleep 1; Shot "done-$rate"
  if ($rate -eq 2) { [Windows.Forms.SendKeys]::SendWait('^+e'); Start-Sleep 3; Shot 'dialog'; [Windows.Forms.SendKeys]::SendWait("$dir\dialog.mp3"); Start-Sleep 1; [Windows.Forms.SendKeys]::SendWait('{ENTER}'); WaitFile 'dialog.mp3'; Shot 'done-dialog' }
  Stop-Process -Id $p.Id -Force; Start-Sleep 2
}
Note ("files: " + ((Get-ChildItem $out -Recurse -File | ForEach-Object Name) -join ', '))

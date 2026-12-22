$ErrorActionPreference = 'Stop'
$exe = (Resolve-Path "build-app\Release\HEM Rework Playground.exe").Path
$docs = [Environment]::GetFolderPath('MyDocuments')
$lib = Join-Path $docs 'Hybrid Elite Mafia\Rework Playground\Library'
$set = Join-Path $env:APPDATA 'Hybrid Elite Mafia\Rework Playground'
New-Item -ItemType Directory -Force "$lib\Audio", $set, shots | Out-Null
$wav = Get-ChildItem demo-stems -Filter *.wav | Where-Object Name -match 'drum' | Select-Object -First 1
Copy-Item $wav.FullName "$lib\Audio\Test Beat.wav"
Set-Content "$set\settings.json" '{ "forgeMode": "2" }'
$json = '{ "app": "HEM Rework Playground", "version": 1, "entries": [ { "id": "t1", "file": "Audio/Test Beat.wav", "title": "Test Beat", "kind": "Beat", "measured": false, "facts": {} } ] }'
Set-Content "$lib\library.json" $json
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
function Entry { (Get-Content "$lib\library.json" -Raw | ConvertFrom-Json).entries[0] }
function Say($t) { $e = Entry; Write-Host "::notice title=click::$t -> bpm $($e.facts.bpm), byHand $($e.bpmByHand), measured $($e.measured)" }
# a picture at the normal size first
Start-Process $exe -ArgumentList '--offline', '--exit-after', '6', '--screenshot', "$PWD\shots\library-1600.png", '--tab', '2' -Wait -NoNewWindow
$p = Start-Process $exe -ArgumentList '--offline', '--tab', '2' -PassThru
Start-Sleep 10; $p.Refresh(); $h = $p.MainWindowHandle
$s = [Windows.Forms.Screen]::PrimaryScreen.WorkingArea
[W]::MoveWindow($h, 0, 0, $s.Width, $s.Height, $true) | Out-Null
[W]::SetForegroundWindow($h) | Out-Null; Start-Sleep 3
$r = New-Object W+R; [W]::GetClientRect($h, [ref]$r) | Out-Null; $o = New-Object W+P; [W]::ClientToScreen($h, [ref]$o) | Out-Null
Write-Host "::notice title=window::screen $($s.Width)x$($s.Height), client $($r.r)x$($r.b) at $($o.x),$($o.y)"
function Click($fx, $fy) { [W]::SetCursorPos([int]($o.x + $fx * $r.r), [int]($o.y + $fy * $r.b)) | Out-Null; Start-Sleep -Milliseconds 400; [W]::mouse_event(2, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 200; [W]::mouse_event(4, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 900 }
Shot 'live-0'; Say 'measured by the app'
if (Test-Path ci-temp\points.ps1) { . .\ci-temp\points.ps1 }
if (-not $p.HasExited) { $p.CloseMainWindow() | Out-Null; Start-Sleep 3 }
if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force }
Say 'at the end'

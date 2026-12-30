# Uses the home panel as a person would, over a plain backdrop. Keys are only sent while the bar has the keyboard.
# The pictures can show real notifications, so they stay private. No notification is touched.
param([string]$Exe, [string]$Dir, [int]$Apps)
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices;
public class U {
  public struct R { public int L, T, Rt, B; }
  public struct F { public uint size; public IntPtr h; public uint how, n, ms; }
  public struct LI { public uint size, time; }
  [DllImport("user32")] public static extern bool SetProcessDpiAwarenessContext(IntPtr v);
  [DllImport("user32", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindowEx(IntPtr p, IntPtr a, string c, string t);
  [DllImport("user32")] public static extern bool GetWindowRect(IntPtr h, out R r);
  [DllImport("user32")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32")] public static extern bool IsWindow(IntPtr h);
  [DllImport("user32")] public static extern bool IsIconic(IntPtr h);
  [DllImport("user32")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32")] public static extern IntPtr WindowFromPoint(System.Drawing.Point p);
  [DllImport("user32")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32")] public static extern void mouse_event(uint f, int x, int y, int d, IntPtr e);
  [DllImport("user32")] public static extern bool FlashWindowEx(ref F f);
  [DllImport("user32")] public static extern bool GetLastInputInfo(ref LI l);
  public static uint Idle() { LI l = new LI(); l.size = 8; GetLastInputInfo(ref l); return (uint)Environment.TickCount - l.time; }
}
'@ -ReferencedAssemblies System.Drawing
[void][U]::SetProcessDpiAwarenessContext([IntPtr](-4))
$zero = [IntPtr]::Zero; $none = [NullString]::Value; $script:bad = 0
if ([U]::Idle() -lt 8000) { 'somebody is using the computer, try later'; return }
function Rest($ms) { $e = (Get-Date).AddMilliseconds($ms); while ((Get-Date) -lt $e) { [System.Windows.Forms.Application]::DoEvents(); Start-Sleep -Milliseconds 10 } }
function Check($what, $ok) { if ($ok) { "ok    $what" } else { "FAIL  $what"; $script:bad++ } }
function Until($ms, $test) { $e = (Get-Date).AddMilliseconds($ms); while ((Get-Date) -lt $e) { if (& $test) { return $true }; Rest 40 }; $false }
function Mine($id, $class, $title, $seen) { $h = $zero; while (($h = [U]::FindWindowEx($zero, $h, $class, $title)) -ne $zero) { $o = 0; [void][U]::GetWindowThreadProcessId($h, [ref]$o); if ($o -eq $id -and (-not $seen -or [U]::IsWindowVisible($h))) { return $h } }; $zero }
function Shot($name) { $b = New-Object System.Drawing.Bitmap $f.Width, $f.Height; [System.Drawing.Graphics]::FromImage($b).CopyFromScreen($f.Left, $f.Top, 0, 0, $b.Size); $b.Save("$Dir\$name.png") }
function Go($x, $y) { [void][U]::SetCursorPos($x, $y); [U]::mouse_event(1, 1, 0, 0, $zero); Rest 60 }
function Press($down, $up) { [U]::mouse_event($down, 0, 0, 0, $zero); Rest 40; [U]::mouse_event($up, 0, 0, 0, $zero); Rest 60 }
function Peek() { [void](Until 1500 { $h = Mine $p.Id 'BloodySmoothPeek' $none $true; $h -ne $zero }); Rest 250; Mine $p.Id 'BloodySmoothPeek' $none $true }
function Rect($h) { $q = New-Object U+R; [void][U]::GetWindowRect($h, [ref]$q); $q }
$wa = [System.Windows.Forms.Screen]::PrimaryScreen.WorkingArea
$k = [System.Drawing.Graphics]::FromHwnd($zero).DpiX / 96
$f = New-Object System.Windows.Forms.Form
$f.FormBorderStyle = 'None'; $f.StartPosition = 'Manual'; $f.ShowInTaskbar = $false; $f.TopMost = $true
$f.Bounds = New-Object System.Drawing.Rectangle $wa.Left, ($wa.Top + 60), $wa.Width, ($wa.Height - 60)
$f.add_Paint({ param($s, $e) $b = New-Object System.Drawing.Drawing2D.LinearGradientBrush $s.ClientRectangle, ([System.Drawing.Color]::FromArgb(34, 60, 110)), ([System.Drawing.Color]::FromArgb(170, 70, 120)), 0; $e.Graphics.FillRectangle($b, $s.ClientRectangle); $e.Graphics.DrawString('Test window of Bloody Smooth. It closes by itself.', $s.Font, [System.Drawing.Brushes]::White, 20, 124) })
$old = [System.Windows.Forms.Cursor]::Position
$env:BLOODY_SMOOTH_HOME = Join-Path $env:TEMP 'bloody-smooth-drive-home'
if (Test-Path "$env:BLOODY_SMOOTH_HOME\home.txt") { Remove-Item "$env:BLOODY_SMOOTH_HOME\home.txt" }
$clip = [System.Windows.Forms.Clipboard]::GetText(); $log = Join-Path $env:TEMP 'bloody-smooth-player.txt'; $player = $null
$f.Show(); if (-not (Test-Path $Exe)) { "FAIL  $Exe is not there"; if ($f) { $f.Close() }; exit 1 }
$p = Start-Process $Exe -PassThru
function Bar { Mine $p.Id $none 'Bloody Smooth bar' $true }
function Keys($s) { if ([U]::GetForegroundWindow() -ne (Bar)) { Check "the bar has the keyboard before '$s'" $false; return }; [System.Windows.Forms.SendKeys]::SendWait($s); Rest 250 }
function IsOpen { $q = Rect (Bar); ($q.B - $q.T) -gt 300 }
function Open-Home { $q = Rect (Bar); Go ($q.Rt - [int]((52 + 42 * $Apps + 8 + 60) * $k)) ($q.T + [int](23 * $k)); Press 2 4; [void](Until 1500 { IsOpen }); Rest 300 }
# With a player at the top, all that is below it moves down.
function Hit($x, $y, [switch]$Player) { $q = Rect (Bar); if (-not $Player -and $y -gt 78 -and ($q.B - $q.T) / $k -gt 610) { $y += 84 }; Go ($q.Rt - [int]((456 - $x) * $k)) ($q.T + [int]($y * $k)); Press 2 4; Rest 200 }
function Kept { $t = "$env:BLOODY_SMOOTH_HOME\home.txt"; if (Test-Path $t) { Get-Content $t -Raw } else { '' } }
try {
  [void](Until 4000 { (Bar) -ne $zero }); Rest 1200
  Open-Home; Check 'the pill opens the panel' (IsOpen)
  Check 'the panel has the keyboard' ([U]::GetForegroundWindow() -eq (Bar)); Shot 'home-0-first'
  for ($i = 0; $i -lt 5; $i++) { Hit 43 106 }
  Hit 235 106; $began = Get-Date; Rest 1300; Shot 'home-1-timer'
  Keys 'Dentist at 3 pm tomorrow'; Shot 'home-2-typing'; Keys '{ENTER}'; Rest 300; Shot 'home-3-plan'
  Check 'the plan is kept with its time' ((Kept) -match "p\t\d+\t900\tDentist")
  Hit 227 159; Keys 'buy milk{ENTER}'; Keys 'call the bank{ENTER}'; Check 'to-dos are kept' ((Kept) -match "t\t0\tbuy milk")
  Hit 150 204; Check 'a click ticks one off' ((Kept) -match "t\t1\tbuy milk"); Shot 'home-4-todo'
  Hit 417 244; Check 'the cross removes one' (-not ((Kept) -match 'call the bank'))
  Hit 60 401; Rest 200; Shot 'home-5-month'; Hit 60 201
  [System.Windows.Forms.Clipboard]::SetText('first copy'); Rest 400; [System.Windows.Forms.Clipboard]::SetText('second copy'); Rest 400
  Hit 88 159; Shot 'home-6-copied'; Hit 150 244
  Check 'a click on a copied line copies it again' ([System.Windows.Forms.Clipboard]::GetText() -eq 'first copy')
  Check 'and closes the panel' (Until 1000 { -not (IsOpen) })
  Open-Home; Hit 366 159; Rest 400; Shot 'home-7-notes'
  Keys '{ESC}'; Check 'Escape closes the panel' (Until 1000 { -not (IsOpen) }); Rest 1500; Shot 'home-8-pill-timer'
  Open-Home; Go ($wa.Left + 300) ($wa.Top + 300); Press 2 4; Check 'a click elsewhere closes it' (Until 1000 { -not (IsOpen) })
  $player = Start-Process powershell -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$PSScriptRoot\test_player.ps1`" -Log `"$log`"" -WindowStyle Hidden -PassThru
  Check 'the test player plays' (Until 9000 { (Test-Path $log) -and (Get-Content $log -ErrorAction SilentlyContinue) -eq 'Playing' })
  Rest 1000; Open-Home; Shot 'home-9-music'; Hit 372 116 -Player
  Check 'the button pauses the music' (Until 2500 { (Get-Content $log -ErrorAction SilentlyContinue) -eq 'Paused' }); Rest 300; Shot 'home-10-paused'; Hit 372 116 -Player
  Check 'and plays it again' (Until 2500 { (Get-Content $log -ErrorAction SilentlyContinue) -eq 'Playing' }); Keys '{ESC}'
  while (((Get-Date) - $began).TotalSeconds -lt 62.5) { Rest 200 }
  Shot 'home-11-time-up'; Rest 16500; Shot 'home-12-pill-music'
  $x = Get-Process -Id $p.Id; "after use: private $([math]::Round($x.PrivateMemorySize64/1MB,1)) MB"
  Stop-Process -Id $p.Id; Rest 300; $p = Start-Process $Exe -PassThru; [void](Until 4000 { (Bar) -ne $zero }); Rest 1500
  Open-Home; Hit 227 159; Shot 'home-13-again'; Check 'to-dos and plans outlast a restart' ((Kept) -match 'buy milk' -and (Kept) -match 'Dentist')
} finally {
  & "$PSScriptRoot\history_clean.ps1"
  if ($clip) { [System.Windows.Forms.Clipboard]::SetText($clip) }
  if ($player -and -not $player.HasExited) { Stop-Process -Id $player.Id }
  if (-not $p.HasExited) { Stop-Process -Id $p.Id }
  [System.Windows.Forms.Cursor]::Position = $old; $f.Close()
}
"$script:bad failed"

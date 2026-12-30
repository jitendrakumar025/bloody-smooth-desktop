# Chooses other languages in the settings while a folder window and the task manager are open, and looks whether all follow.
param([string]$Exe, [string]$Dir, [string]$Lang, [string]$Part = "all")
# Nobody's own pinned folders in the pictures.
$env:BLOODY_SMOOTH_TEST_PINS = "$PSScriptRoot\pins.txt"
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
  [DllImport("user32")] public static extern void keybd_event(byte v, byte s, uint f, IntPtr e);
  [DllImport("user32", SetLastError = true)] public static extern bool RegisterHotKey(IntPtr h, int id, uint m, uint v);
  [DllImport("user32")] public static extern bool UnregisterHotKey(IntPtr h, int id);
  [DllImport("dwmapi")] public static extern int DwmGetWindowAttribute(IntPtr h, int a, out int v, int n);
  public static uint Idle() { LI l = new LI(); l.size = 8; GetLastInputInfo(ref l); return (uint)Environment.TickCount - l.time; }
}
'@ -ReferencedAssemblies System.Drawing
Add-Type 'using System; using System.Runtime.InteropServices; public class V { [DllImport("user32")] public static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int w, int t, uint f); [DllImport("user32")] public static extern bool EndMenu(); [DllImport("user32")] static extern IntPtr FindWindow(string c, string t); [DllImport("user32")] static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l); public static void Esc() { IntPtr m = FindWindow("#32768", null); if (m != IntPtr.Zero) PostMessage(m, 0x100, (IntPtr)0x1B, IntPtr.Zero); } }'
[void][U]::SetProcessDpiAwarenessContext([IntPtr](-4))
$zero = [IntPtr]::Zero; $none = [NullString]::Value; $script:bad = 0
if ([U]::Idle() -lt 8000) { 'somebody is using the computer, try later'; return }
function Rest($ms) { $e = (Get-Date).AddMilliseconds($ms); while ((Get-Date) -lt $e) { [System.Windows.Forms.Application]::DoEvents(); Start-Sleep -Milliseconds 10 } }
function Check($what, $ok) { if ($ok) { "ok    $what" } else { "FAIL  $what"; $script:bad++ } }
function Until($ms, $test) { $e = (Get-Date).AddMilliseconds($ms); while ((Get-Date) -lt $e) { if (& $test) { return $true }; Rest 40 }; $false }
function Mine($id, $class, $title, $seen) { $h = $zero; while (($h = [U]::FindWindowEx($zero, $h, $class, $title)) -ne $zero) { $o = 0; [void][U]::GetWindowThreadProcessId($h, [ref]$o); if ($o -eq $id -and (-not $seen -or [U]::IsWindowVisible($h))) { return $h } }; $zero }
function Shot($name) { $b = New-Object System.Drawing.Bitmap $f.Width, $f.Height; [System.Drawing.Graphics]::FromImage($b).CopyFromScreen($f.Left, $f.Top, 0, 0, $b.Size); $b.Save("$Dir\$name.png") }
# Stops when somebody moves the mouse while the test runs.
$script:last = $null
function Mine-Still { $c = [System.Windows.Forms.Cursor]::Position; if ($script:last -and ([math]::Abs($c.X - $last.X) -gt 6 -or [math]::Abs($c.Y - $last.Y) -gt 6)) { throw 'somebody uses the mouse, stopped' } }
function Go($x, $y) { Mine-Still; [void][U]::SetCursorPos($x, $y); [U]::mouse_event(1, 1, 0, 0, $zero); Rest 60; $script:last = [System.Windows.Forms.Cursor]::Position }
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
$env:BLOODY_SMOOTH_HOME = Join-Path $env:TEMP "bloody-smooth-drive-tour"
function Bar { Mine $p.Id $none 'Bloody Smooth bar' $true }
function IsOpen { $q = Rect (Bar); ($q.B - $q.T) -gt 200 * $k }
function Keys($s) { if ([U]::GetForegroundWindow() -ne (Bar)) { Check "the panel has the keyboard before '$s'" $false; return }; [System.Windows.Forms.SendKeys]::SendWait($s); Rest 200 }
function Chord($a, $b) { [U]::keybd_event($a, 0, 0, $zero); Rest 30; [U]::keybd_event($b, 0, 0, $zero); Rest 30; [U]::keybd_event($b, 0, 2, $zero); Rest 30; [U]::keybd_event($a, 0, 2, $zero); Rest 350 }
function WinV { Chord 0x5B 0x56 }
function AltSpace { Chord 0x12 0x20 }
# A place on a panel that is W points wide.
function Hit($x, $y, $W) { $q = Rect (Bar); Go (($q.L + $q.Rt) / 2 - [int](($W / 2 - $x) * $k)) ($q.T + [int]($y * $k)); Press 2 4; Rest 200 }
function Back { [U]::GetForegroundWindow() -eq $f.Handle }
function Has($s) { Until 1000 { (Get-Content "$env:BLOODY_SMOOTH_HOME\settings.txt" -ErrorAction SilentlyContinue) -contains $s } }
$env:BLOODY_SMOOTH_TEST_LANG = $Lang
if (-not (Test-Path $env:BLOODY_SMOOTH_HOME)) { [void](New-Item -ItemType Directory $env:BLOODY_SMOOTH_HOME) }
Get-ChildItem $env:BLOODY_SMOOTH_HOME -File | Remove-Item
"name=Ada`ngithub=" | Set-Content "$env:BLOODY_SMOOTH_HOME\settings.txt" -Encoding ASCII
function Page($i) { Hit 100 (84 + 40 * $i) 880 }
function Settings { $q = Rect (Bar); Go ($q.L + 60) ($q.B - [int](23 * $k)); Press 8 16; Rest 350; Around 'menu' ($q.L - 40) ($q.B - 420) 520 420; [System.Windows.Forms.SendKeys]::SendWait('{DOWN}{ENTER}'); Rest 450 }
function Around($name, $x, $y, $w, $h) { $b = New-Object System.Drawing.Bitmap ([int]$w), ([int]$h); try { [System.Drawing.Graphics]::FromImage($b).CopyFromScreen([int]$x, [int]$y, 0, 0, $b.Size) } catch { Check "a picture of $name" $false; throw "the screen is off or locked" }; $b.Save("$Dir\$Lang-$name.png") }
function Of($h, $name) { $q = Rect $h; Around $name $q.L $q.T ($q.Rt - $q.L) ($q.B - $q.T) }
function Bar-Shot($name) { Rest 150; Of (Bar) $name }
function At($h, $x, $y) { $o = Rect $h; Go ($o.L + [int](($x + 8) * $k)) ($o.T + [int](($y + 32) * $k)) }
function Close-It { if ([U]::GetForegroundWindow() -eq (Bar)) { [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Rest 350 } }
$f.Show(); $f.Activate(); Go ($f.Left + 100) ($f.Top + 60); Press 2 4
$p = Start-Process $Exe -PassThru; $more = @()
try {
  [void](Until 4000 { (Bar) -ne $zero }); Rest 1000
  function Open-One($what, $name) { $t = Start-Process $Exe $what -PassThru; $script:more += $t; [void](Until 5000 { $t.Refresh(); $t.MainWindowHandle -ne $zero }); $t }
  $tasks = Open-One '--tasks' 'tasks'; $files = Open-One "--files `"$PSScriptRoot\sample`"" 'files'; Rest 1200
  $f.TopMost = $false
  function Title($t) { $t.Refresh(); $t.MainWindowTitle }
  function Choose($n) { Go (($q.L + $q.Rt) / 2 + [int]((800 - 440) * $k)) ($q.T + [int]((68 + 28 + 150 + 28) * $k)); Press 2 4; Rest 400; [System.Windows.Forms.SendKeys]::SendWait("{DOWN $n}"); Rest 200; Around "menu-$n" ($q.L) ($q.T) 1400 900; [System.Windows.Forms.SendKeys]::SendWait('{ENTER}'); Rest 700 }
  Check 'the task manager begins in English' ((Title $tasks) -eq 'Task Manager')
  Settings; Check 'the settings open' (IsOpen); $q = Rect (Bar); Check 'they have the keyboard' ([U]::GetForegroundWindow() -eq (Bar))
  Choose 4; Check 'German is kept' (Has 'language=3'); Check 'the open task manager follows' (Until 3000 { (Title $tasks) -eq 'Task-Manager' }); Bar-Shot 'de'
  [void][V]::SetWindowPos($files.MainWindowHandle, [IntPtr](-1), 0, 0, 0, 0, 0x13); Rest 500; Of $files.MainWindowHandle 'files-de'
  [void][V]::SetWindowPos($tasks.MainWindowHandle, [IntPtr](-1), 0, 0, 0, 0, 0x13); Rest 500; Of $tasks.MainWindowHandle 'tasks-de'
  foreach ($t in $files, $tasks) { [void][V]::SetWindowPos($t.MainWindowHandle, [IntPtr](-2), 0, 0, 0, 0, 0x13) }; Rest 300
  if (-not (IsOpen)) { Settings }; $q = Rect (Bar); Choose 14; Check 'Japanese is kept' (Has 'language=13'); Bar-Shot 'ja'; Check 'and the task manager again' (Until 3000 { (Title $tasks) -ne 'Task-Manager' }); (Title $tasks).Length
  $q = Rect (Bar); Choose 1; Check 'and back to the one of Windows' (Has 'language=0'); Check 'which the task manager shows too' (Until 3000 { (Title $tasks) -eq 'Task Manager' }); Bar-Shot 'back'; Close-It
  Stop-Process -Id $p.Id; Rest 300; (Get-Content "$env:BLOODY_SMOOTH_HOME\settings.txt") -replace 'language=0', 'language=5' | Set-Content "$env:BLOODY_SMOOTH_HOME\settings.txt" -Encoding ASCII
  $p = Start-Process $Exe -PassThru; [void](Until 4000 { (Bar) -ne $zero }); Rest 1000; Bar-Shot 'fr-start'
} finally {
  foreach ($t in @($p) + $more) { if (-not $t.HasExited) { Stop-Process -Id $t.Id } }
  [System.Windows.Forms.Cursor]::Position = $old; $f.Close()
}
"$Lang $script:bad failed"

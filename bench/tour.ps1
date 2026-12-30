# Goes through the screens in one language, takes a picture of each, and lets the program note texts that are cut off.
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
  if ($Part -in 'all', 'bar') {
    Settings; Check 'the settings open' (IsOpen); Bar-Shot 'set-0'
    foreach ($i in 1..9) { Page $i; Bar-Shot "set-$i"; if ($i -in 1, 2, 3, 6) { [U]::mouse_event(0x800, 0, 0, -1200, $zero); Rest 200; Bar-Shot "set-$i-end"; [U]::mouse_event(0x800, 0, 0, 1200, $zero); Rest 100 } }
    Close-It
    Chord 0x5B 0x4E; Check 'the home panel opens' (IsOpen); $q = Rect (Bar)
    foreach ($i in 0..2) { $y = 159; if (($q.B - $q.T) / $k -gt 610) { $y += 84 }; Go ($q.Rt - [int]((456 - 91 - 142 * $i) * $k)) ($q.T + [int]($y * $k)); Press 2 4; Rest 150; Bar-Shot "home-$i" }
    Close-It
    [U]::keybd_event(0x5B, 0, 0, $zero); Rest 40; [U]::keybd_event(0x5B, 0, 2, $zero); Rest 600; Check 'Start opens' (IsOpen); Bar-Shot 'start-0'
    if ([U]::GetForegroundWindow() -eq (Bar)) { [System.Windows.Forms.SendKeys]::SendWait('timer 5'); Rest 400; Bar-Shot 'start-1'; [System.Windows.Forms.SendKeys]::SendWait('^aa'); Rest 400; Bar-Shot 'start-2' }
    Close-It; if (IsOpen) { Close-It }
    Chord 0x5B 0x41; Check 'the quick settings open' (IsOpen); Bar-Shot 'quick'; Close-It
    WinV; Check 'the list of copies opens' (IsOpen); Bar-Shot 'clips'; Close-It
    AltSpace; Rest 200; if ([U]::GetForegroundWindow() -eq (Bar)) { [System.Windows.Forms.SendKeys]::SendWait('wi'); Rest 500; Bar-Shot 'seek' }; Close-It; if (IsOpen) { Close-It }
  }
  if ($Part -in 'all', 'windows') {
    $t = Start-Process $Exe '--tasks' -PassThru; $more += $t; [void](Until 5000 { $t.Refresh(); $t.MainWindowHandle -ne $zero }); $h = $t.MainWindowHandle; [void][V]::SetWindowPos($h, [IntPtr](-1), 0, 0, 0, 0, 3); Rest 1800; Of $h 'tasks-0'
    foreach ($i in 1..7) { At $h 28 (12 + 44 * $i + 20); Press 2 4; Rest 500; Of $h "tasks-$i" }
    Stop-Process -Id $t.Id; Rest 200
    $t = Start-Process $Exe "--files `"$PSScriptRoot\sample`"" -PassThru; $more += $t; [void](Until 5000 { $t.Refresh(); $t.MainWindowHandle -ne $zero }); $h = $t.MainWindowHandle; [void][V]::SetWindowPos($h, [IntPtr](-1), 0, 0, 0, 0, 3); Rest 900; Of $h 'files-0'
    At $h 420 (168 + 48); Press 2 4; Rest 100; Press 8 16; Rest 400; Of $h 'files-1-menu'; [V]::Esc(); Rest 300
    At $h 420 600; Press 8 16; Rest 400; Of $h 'files-2-menu'; [V]::Esc(); Rest 200
  }
} finally {
  foreach ($t in @($p) + $more) { if (-not $t.HasExited) { Stop-Process -Id $t.Id } }
  [System.Windows.Forms.Cursor]::Position = $old; $f.Close()
}
"$Lang $script:bad failed"

# Uses Start and its search as a person would, over a plain backdrop. Keys are only sent while the bar has the keyboard.
# Puts the pointer back afterwards. The pictures show names of installed apps and recent files, so they stay private.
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
  [DllImport("user32", CharSet = CharSet.Unicode)] static extern int GetMenuStringW(IntPtr m, uint i, System.Text.StringBuilder s, int n, uint f);
  [DllImport("user32")] static extern int GetMenuItemCount(IntPtr m);
  [DllImport("user32")] static extern bool GetMenuItemRect(IntPtr h, IntPtr m, uint i, out R r);
  [DllImport("user32")] static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  // The lines of the menu h, and the middle of one of them.
  public static string[] Lines(IntPtr h) { IntPtr m = SendMessageW(h, 0x1E1, IntPtr.Zero, IntPtr.Zero); int n = Math.Max(GetMenuItemCount(m), 0); string[] a = new string[n]; for (uint i = 0; i < n; i++) { var s = new System.Text.StringBuilder(200); GetMenuStringW(m, i, s, 200, 0x400); a[i] = s.ToString(); } return a; }
  public static System.Drawing.Point Mid(IntPtr h, int i) { R r; GetMenuItemRect(IntPtr.Zero, SendMessageW(h, 0x1E1, IntPtr.Zero, IntPtr.Zero), (uint)i, out r); return new System.Drawing.Point((r.L + r.Rt) / 2, (r.T + r.B) / 2); }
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
$env:BLOODY_SMOOTH_HOME = Join-Path $env:TEMP 'bloody-smooth-drive-start'
$clip = [System.Windows.Forms.Clipboard]::GetText()
$own = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'bloody-smooth-check-7341.txt'; Set-Content $own 'made by a test'
$f.Show(); if (-not (Test-Path $Exe)) { "FAIL  $Exe is not there"; if ($f) { $f.Close() }; exit 1 }
$asked = Join-Path $env:TEMP 'bloody-smooth-drive-start-admin.txt'; if (Test-Path $asked) { Remove-Item $asked }; $env:BLOODY_SMOOTH_TEST_ADMIN = $asked
$gear = Join-Path $env:TEMP 'bloody-smooth-gear.txt'; if (Test-Path $gear) { Remove-Item $gear }; $env:BLOODY_SMOOTH_TEST_LAUNCH = $gear
$p = Start-Process $Exe -PassThru
function Bar { Mine $p.Id $none 'Bloody Smooth bar' $true }
function Keys($s) { if ([U]::GetForegroundWindow() -ne (Bar)) { Check "the bar has the keyboard before '$s'" $false; return }; [System.Windows.Forms.SendKeys]::SendWait($s); Rest 250 }
function IsOpen { $q = Rect (Bar); ($q.B - $q.T) -gt 300 }
function Open-Start { $q = Rect (Bar); Go ($q.Rt - [int]((25 + 42 * $Apps) * $k)) ($q.T + [int](23 * $k)); Press 2 4; [void](Until 1500 { IsOpen }); Rest 250 }
try {
  [void](Until 4000 { (Bar) -ne $zero }); Rest 1500
  Open-Start; Check 'the button opens Start' (IsOpen)
  Check 'Start has the keyboard' ([U]::GetForegroundWindow() -eq (Bar))
  Shot 'start-0-first'; Rest 1200; Shot 'start-1-all'
  Keys 'notepad'; Rest 500; Shot 'start-2-app'
  Keys '{ESC}'; Check 'Escape first clears the search' (IsOpen); Shot 'start-3-cleared'
  Keys '12*{(}3{+}4{)}'; Shot 'start-4-sum'
  Keys '{ESC}'; Keys 'wallpaper'; Rest 300; Shot 'start-5-setting'
  Keys '{ESC}'; Keys '7341 check'; Rest 500; Shot 'start-6-files'
  Keys '{ESC}'; Keys '{DOWN}{DOWN}{RIGHT}'; Shot 'start-7-keys'
  $q = Rect (Bar); Go ($q.Rt - 400) ($q.T + 500); [U]::mouse_event(0x800, 0, 0, -480, $zero); Rest 900; Shot 'start-8-scrolled'
  Go ($q.Rt - [int](37 * $k)) ($q.B - [int](37 * $k)); Press 2 4
  Check 'the power button opens its menu' (Until 1500 { (Mine $p.Id '#32768' $none $true) -ne $zero }); Rest 200; Shot 'start-9-power'
  [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Rest 400
  Check 'closing the menu leaves Start open' (IsOpen)
  Keys '{ESC}'; Check 'Escape closes Start' (Until 1000 { -not (IsOpen) })
  Open-Start; $q = Rect (Bar); Go ($q.Rt - [int](117 * $k)) ($q.B - [int](37 * $k)); Check 'the gear says its name' (Until 1500 { (Mine $p.Id 'BloodySmoothName' $none $true) -ne $zero }); Rest 200; Shot 'start-10-gear'
  Press 2 4; Check 'it opens the settings of Windows' (Until 2000 { (Get-Content $gear -ErrorAction SilentlyContinue) -eq 'ms-settings:' }); Go (($wa.Left + $wa.Right) / 2) ($wa.Top + 200); Check 'and closes Start and the name' (Until 1000 { -not (IsOpen) -and (Mine $p.Id 'BloodySmoothName' $none $true) -eq $zero })
  Open-Start; Keys '7*6'; Keys '{ENTER}'; Check 'Enter on a sum closes Start' (Until 1000 { -not (IsOpen) })
  Check 'and copies the result' ([System.Windows.Forms.Clipboard]::GetText() -eq '42')
  if ($clip) { [System.Windows.Forms.Clipboard]::SetText($clip) }
  Open-Start; Go ($wa.Left + 300) ($wa.Top + 300); Press 2 4; Check 'a click elsewhere closes Start' (Until 1000 { -not (IsOpen) })
  $had = @(Get-Process charmap -ErrorAction SilentlyContinue | ForEach-Object Id)
  Open-Start; Rest 600; Keys 'character map'; Rest 200; Keys '{ENTER}'
  $new = $null; Check 'Enter starts the app that was found' (Until 5000 { $script:new = Get-Process charmap -ErrorAction SilentlyContinue | Where-Object { $had -notcontains $_.Id } | Select-Object -First 1; $null -ne $new })
  if ($new) { Stop-Process -Id $new.Id }
  $c = [Diagnostics.Stopwatch]::StartNew(); Check 'and Start is closed' (Until 1000 { -not (IsOpen) }); "closed after $($c.ElapsedMilliseconds) ms"
  # Only written down, no prompt of Windows appears
  $had = @(Get-Process charmap -ErrorAction SilentlyContinue | ForEach-Object Id)
  Open-Start; Rest 300; Keys 'character map'; Rest 200; Keys '^{ENTER}'; Check 'Ctrl+Enter asks for it as administrator' ((Until 3000 { Test-Path $asked }) -and "$(Get-Content $asked)" -like "runas`t*"); Check 'once, and starts nothing in the ordinary way' (@(Get-Content $asked).Count -eq 1 -and -not (Get-Process charmap -ErrorAction SilentlyContinue | Where-Object { $had -notcontains $_.Id })); Check 'and Start is closed again' (Until 1000 { -not (IsOpen) })
  # The right button. Nothing is started as administrator and no page of Windows opens, it is only written down.
  function Menu { $script:m = Mine $p.Id '#32768' $none $true; if ($m -ne $zero) { [U]::Lines($m) } else { @() } }
  function Take($text) { $i = [array]::IndexOf(@(Menu), $text); if ($i -lt 0) { return $false }; $at = [U]::Mid($m, $i); Go $at.X $at.Y; Press 2 4; Rest 400; $true }
  function Right-Click-First { $q = Rect (Bar); Go ($q.Rt - [int](320 * $k)) ($q.T + [int](84 * $k)); Press 8 16; [void](Until 1500 { @(Menu).Count -gt 0 }); Rest 200 }
  Remove-Item $asked; $wrote = Join-Path $env:BLOODY_SMOOTH_HOME 'pins.txt'
  Open-Start; Rest 300; Keys 'character map'; Rest 300; Right-Click-First; $all = @(Menu); Shot 'start-11-menu'
  Check "the right button offers what can be done ($($all -join ', '))" (($all -join '|') -eq 'Open|Run as administrator|Open file location||Pin to bar||Uninstall')
  [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Rest 300; Check 'Escape leaves Start open' (IsOpen)
  Right-Click-First; Check 'Run as administrator' ((Take 'Run as administrator') -and (Until 3000 { Test-Path $asked }) -and -not (IsOpen))
  Open-Start; Rest 300; Keys 'character map'; Rest 300; Right-Click-First; Check 'Pin to bar' (Take 'Pin to bar'); Rest 300; Check 'Start stays open' (IsOpen); Shot 'start-12-pinned'
  Right-Click-First; Check 'and it can be taken away again' (@(Menu) -contains 'Unpin from bar'); Check 'Unpin from bar' (Take 'Unpin from bar')
  Right-Click-First; Check 'Uninstall leads to the apps of Windows' ((Take 'Uninstall') -and (Until 2000 { (Get-Content $gear) -contains 'ms-settings:appsfeatures' }))
  $had = @(Get-Process charmap -ErrorAction SilentlyContinue | ForEach-Object Id); Open-Start; Rest 300; Keys 'character map'; Rest 300; Right-Click-First; $done = Take 'Open'; $new = $null
  Check 'Open opens it' ($done -and (Until 5000 { $script:new = Get-Process charmap -ErrorAction SilentlyContinue | Where-Object { $had -notcontains $_.Id } | Select-Object -First 1; $null -ne $new })); if ($new) { Stop-Process -Id $new.Id }
  Rest 500; $x = Get-Process -Id $p.Id; "after use: private $([math]::Round($x.PrivateMemorySize64/1MB,1)) MB"
} finally {
  Remove-Item $own; if (Test-Path $asked) { Remove-Item $asked }
  if (-not $p.HasExited) { Stop-Process -Id $p.Id }
  [System.Windows.Forms.Cursor]::Position = $old; $f.Close()
}
"$script:bad failed"

# Uses the window switcher and the task manager with real keys and clicks. Only windows and programs of its own are closed.
param([string]$Exe, [string]$Dir, [int]$Apps, [string]$Part = "all")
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
  [DllImport("user32", CharSet = CharSet.Unicode)] public static extern int GetClassName(IntPtr h, System.Text.StringBuilder s, int n);
  [DllImport("user32", CharSet = CharSet.Unicode)] public static extern int GetWindowText(IntPtr h, System.Text.StringBuilder s, int n);
  [DllImport("user32")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32")] public static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int w, int b, uint f);
  [DllImport("user32")] public static extern bool ClientToScreen(IntPtr h, ref System.Drawing.Point p);
  [DllImport("user32")] public static extern bool GetClientRect(IntPtr h, out R r);
  [DllImport("dwmapi", EntryPoint = "DwmGetWindowAttribute")] public static extern int DwmRect(IntPtr h, int a, out R r, int n);
  [DllImport("user32")] public static extern bool ShowWindow(IntPtr h, int n);
  [DllImport("dwmapi")] public static extern int DwmGetWindowAttribute(IntPtr h, int a, out int v, int n);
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

$work = Join-Path $env:TEMP 'bloody-smooth-drive-turn'; [void](New-Item -ItemType Directory -Force $work)
$env:BLOODY_SMOOTH_HOME = "$work\home"
if (Get-Process | Where-Object { $_.MainWindowTitle -match 'Harbour' }) { 'a window of somebody else is called like the test windows, try later'; return }
# Four windows of its own in one other process, and two small programs that may be ended.
$forms = @'
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
# Windows hides the first window of a program that was started hidden.
$first = New-Object System.Windows.Forms.Form; $first.Show(); $first.Close()
$all = @(); $i = 0
foreach ($n in 'Harbour plan', 'Harbour photos', 'Harbour budget', 'Harbour letters') {
  $w = New-Object System.Windows.Forms.Form; $w.Text = $n; $w.StartPosition = 'Manual'; $w.Bounds = New-Object System.Drawing.Rectangle (200 + 60 * $i), (100 + 30 * $i), (900 - 90 * $i), (420 + 30 * $i)
  $w.BackColor = [System.Drawing.Color]::FromArgb(@(28, 96, 30, 120)[$i], @(70, 44, 92, 74)[$i], @(120, 96, 70, 32)[$i])
  $l = New-Object System.Windows.Forms.Label; $l.Text = $n; $l.AutoSize = $true; $l.ForeColor = 'White'; $l.Location = New-Object System.Drawing.Point 60, 60; $l.Font = New-Object System.Drawing.Font 'Segoe UI', 34; $w.Controls.Add($l)
  $w.Show(); $all += $w; $i++
}
while ($all | Where-Object { $_.Visible }) { [System.Windows.Forms.Application]::DoEvents(); Start-Sleep -Milliseconds 15 }
'@
$forms | Set-Content "$work\forms.ps1" -Encoding UTF8
# Two copies of a small program of Windows that only waits are ended. If one runs already it belongs to somebody else.
if (Get-Process waitfor -ErrorAction SilentlyContinue) { 'waitfor.exe is in use, try later'; return }
$f.Show(); $f.Activate(); Go ($f.Left + 100) ($f.Top + 60); Press 2 4
if (-not (Test-Path $Exe)) { "FAIL  $Exe is not there"; if ($f) { $f.Close() }; exit 1 }
$p = Start-Process $Exe -PassThru
$w = $null; $tm = $null
function Bar { Mine $p.Id $none 'Bloody Smooth bar' $true }
function IsOpen { $q = Rect (Bar); ($q.B - $q.T) -gt 100 * $k }
function Down($v) { [U]::keybd_event($v, 0, 0, $zero); Rest 25 }
function Up($v) { [U]::keybd_event($v, 0, 2, $zero); Rest 25 }
function Tap($v) { Down $v; Up $v }
# Letters and keys that act may only go to our own switcher.
function Ours { if ([U]::GetForegroundWindow() -eq (Bar)) { return $true }; $g = [U]::GetForegroundWindow(); $o = 0; [void][U]::GetWindowThreadProcessId($g, [ref]$o); Write-Host "FAIL  no keyboard for the switcher (open $(IsOpen), in front: $((Get-Process -Id $o).Name) '$(if ($o -eq $w.Id -or $o -eq $PID) { Front })')"; $script:bad++; $false }
function Word($s) { if (-not (Ours)) { return }; foreach ($c in $s.ToUpper().ToCharArray()) { Tap ([byte]$c) }; Rest 250 }
function Front { $s = New-Object System.Text.StringBuilder 200; [void][U]::GetWindowText([U]::GetForegroundWindow(), $s, 200); $s.ToString() }
function Win($t) { Mine $w.Id $none $t $true }
function Spot($h, $x, $y) { $q = Rect $h; Go ($q.L + [int]($x * $k)) ($q.T + [int]($y * $k)) }
try {
  [void](Until 4000 { (Bar) -ne $zero }); Rest 800
  if ($Part -eq 'stay') {
    # Opens with Ctrl+Alt+Tab many times, letting go of the keys sooner or later, and looks whether the keyboard is there.
    $n = 0; $lost = 0; foreach ($i in 1..40) { $f.Activate(); Rest 60; $gap = 2 + 3 * ($i % 12)
      foreach ($v in 0x11, 0x12, 0x09) { [U]::keybd_event($v, 0, 0, $zero) }; [U]::keybd_event(0x09, 0, 2, $zero); Rest $gap; [U]::keybd_event(0x12, 0, 2, $zero); Rest $gap; [U]::keybd_event(0x11, 0, 2, $zero); Rest 300
      $n++; if ([U]::GetForegroundWindow() -eq (Bar)) { Tap 0x1B; Rest 120 } else { $lost++; Stop-Process -Id $p.Id; Rest 300; $p = Start-Process $Exe -PassThru; [void](Until 4000 { (Bar) -ne $zero }); Rest 600 } }
    Check "the keyboard is there each time ($lost of $n without)" ($lost -eq 0)
  } elseif ($Part -ne 'tasks') {
    $w = Start-Process powershell -ArgumentList '-NoProfile', '-STA', '-ExecutionPolicy', 'Bypass', '-File', "$work\forms.ps1" -WindowStyle Hidden -PassThru
    Check 'the four test windows are open' (Until 9000 { (Win 'Harbour letters') -ne $zero }); Rest 700
    Down 0x12; Tap 0x09; Rest 500; Check 'Alt+Tab opens the switcher' (IsOpen); Check 'and it has the keyboard' ([U]::GetForegroundWindow() -eq (Bar)); Shot 'turn-0-first'
    Word 'harbour'; Shot 'turn-1-search'; Word ' plan'; Up 0x12; Rest 400
    Check 'letting go of Alt goes to the marked window' ((Front) -eq 'Harbour plan'); Check 'and the switcher is gone' (-not (IsOpen))
    Down 0x12; Tap 0x09; Rest 400; Word 'harbour bud'; Up 0x12; Rest 400; Check 'the same with another one' ((Front) -eq 'Harbour budget')
    Down 0x12; Tap 0x09; Up 0x12; Rest 400; Check 'a quick press goes to the last window' ((Front) -eq 'Harbour plan')
    Down 0x12; Tap 0x09; Up 0x12; Rest 400; Check 'and back' ((Front) -eq 'Harbour budget')
    Down 0x12; Tap 0x09; Rest 400; Tap 0x1B; Rest 300; Check 'Escape closes it' (-not (IsOpen)); Up 0x12; Rest 300; Check 'and nothing was switched' ((Front) -eq 'Harbour budget')
    Down 0x12; Tap 0x09; Rest 400; Tap 0x31; Rest 400; Check 'a number jumps' (-not (IsOpen) -and (Front) -eq 'Harbour budget'); Up 0x12
    Down 0x11; Down 0x12; Tap 0x09; Up 0x12; Up 0x11; Rest 500; Check 'with Ctrl it stays open' (IsOpen); Word 'harbour'; Shot 'turn-2-stays'
    Tap 0x27; Tap 0x27; Shot 'turn-3-arrows'; Tap 0x24; Word ' lett'; if (Ours) { Tap 0x2E }; Check 'Delete closes the window' (Until 1500 { (Win 'Harbour letters') -eq $zero }); Rest 500; Shot 'turn-4-closed'
    Tap 0x1B; Rest 200; Word 'harbour ph'; $q = Rect (Bar); Spot (Bar) (($q.Rt - $q.L) / $k / 2) 120; Rest 200; Shot 'turn-5-hover'; Press 2 4; Rest 400; Check 'a click goes to a window' ((Front) -eq 'Harbour photos')
    [void][U]::ShowWindow((Win 'Harbour plan'), 6); Rest 500
    Down 0x11; Down 0x12; Tap 0x09; Up 0x12; Up 0x11; Rest 400; Word 'harbour'; Shot 'turn-6-minimised'; Word ' plan'; if (Ours) { Tap 0x0D }; Rest 600
    Check 'a minimised window comes back' ((Front) -eq 'Harbour plan' -and -not [U]::IsIconic((Win 'Harbour plan')))
    Down 0x11; Down 0x12; Tap 0x09; Up 0x12; Up 0x11; Rest 400; Go ($f.Left + 60) ($f.Top + 40); Press 2 4; Check 'a click elsewhere closes it' (Until 1000 { -not (IsOpen) })
    $x = Get-Process -Id $p.Id; "after use: private $([math]::Round($x.PrivateMemorySize64/1MB,1)) MB, handles $($x.HandleCount)"
  }
  if ($Part -notin 'turn', 'stay') {
    $waits = foreach ($n in 1, 2) { Start-Process "$env:SystemRoot\System32\waitfor.exe" -ArgumentList '/t', '300', "HarbourTest$n" -WindowStyle Hidden -PassThru }; Rest 600
    function Engines { @($waits | Where-Object { -not $_.HasExited }).Count }
    Set-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run' 'HarbourTest' "$env:SystemRoot\System32\waitfor.exe HarbourTest"
    Down 0x11; Down 0x10; Tap 0x1B; Up 0x10; Up 0x11
    $name = [IO.Path]::GetFileNameWithoutExtension($Exe)
    [void](Until 4000 { $script:tm = Get-Process $name -ErrorAction SilentlyContinue | Where-Object { $_.Id -ne $p.Id -and $_.Path -eq (Resolve-Path $Exe).Path } | Select-Object -First 1; $script:tm })
    Check 'Ctrl+Shift+Escape opens the task manager' ($script:tm -and (Until 3000 { (Mine $tm.Id $none 'Task Manager' $true) -ne $zero })); $h = Mine $tm.Id $none 'Task Manager' $true
    Check 'it is in front' (Until 1500 { [U]::GetForegroundWindow() -eq $h }); [void][U]::SetWindowPos($h, [IntPtr](-1), 0, 0, 0, 0, 3)
    function Ours { [U]::GetForegroundWindow() -eq $h }
    function Shoot($name) { $q = New-Object U+R; [void][U]::DwmRect($h, 9, [ref]$q, 16); $b = New-Object System.Drawing.Bitmap ($q.Rt - $q.L), ($q.B - $q.T); [System.Drawing.Graphics]::FromImage($b).CopyFromScreen($q.L, $q.T, 0, 0, $b.Size); $b.Save("$Dir\$name.png") }
    # A place inside the window, without its title bar.
    function At($x, $y) { $o = New-Object System.Drawing.Point 0, 0; [void][U]::ClientToScreen($h, [ref]$o); Go ($o.X + [int]($x * $k)) ($o.Y + [int]($y * $k)) }
    Rest 2500; Shoot 'tasks-0-processes'
    if (Ours) { Word 'waitfor' } else { Check 'the task manager has the keyboard' $false }
    Rest 300; Shoot 'tasks-1-search'; Check 'both test programs run' ((Engines) -eq 2)
    At 76 (100 + 45); Press 2 4; Rest 200; Shoot 'tasks-2-unfolded'
    At 300 (100 + 75); Press 2 4; Rest 200; Shoot 'tasks-3-child'; $r = New-Object U+R; [void][U]::GetClientRect($h, [ref]$r); $wide = $r.Rt / $k
    At ($wide - 74) 30; Press 2 4; Check 'End task ends the one that is marked' (Until 2500 { (Engines) -eq 1 }); Rest 1300; Shoot 'tasks-4-one-left'
    At 300 (100 + 45); Press 2 4; Rest 100; Shoot 'tasks-8-before'; Tap 0x2E; Rest 300; Shoot 'tasks-8-delete'; Check 'Delete ends the other' (Until 2500 { (Engines) -eq 0 })
    Tap 0x1B; Rest 1200
    $i = 1; foreach ($n in 'performance', 'history', 'startup', 'users', 'details', 'services', 'rules') { At 28 (12 + 44 * $i + 20); Press 2 4; Rest 700; Shoot "tasks-5-$n"
      if ($n -eq 'startup') { Word 'harbour'; At 300 (100 + 15); Press 2 4; Tap 0x2E; Rest 400; Shoot 'tasks-6-startup-off'
        $v = (Get-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved\Run' -ErrorAction SilentlyContinue).HarbourTest; Check 'a startup app can be turned off' ($v -and $v[0] -eq 3)
        Tap 0x2E; Rest 400; $v = (Get-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved\Run').HarbourTest; Check 'and on again' ($v -and $v[0] -eq 2) }
      $i++ }
    At 28 (12 + 44 + 20); Press 2 4; Rest 200; if (Ours) { foreach ($j in 1..5) { Tap 0x28; Rest 250; Shoot "tasks-7-meter$j" } }
    Down 0x11; Down 0x10; Tap 0x1B; Up 0x10; Up 0x11; Rest 800
    Check 'a second press opens no second one' (@(Get-Process $name | Where-Object { $_.Path -eq (Resolve-Path $Exe).Path }).Count -eq 2)
    $x = Get-Process -Id $tm.Id; "task manager after use: private $([math]::Round($x.PrivateMemorySize64/1MB,1)) MB, handles $($x.HandleCount)"
    [void][U]::PostMessage($h, 0x10, $zero, $zero); Check 'it closes' (Until 2000 { (Get-Process -Id $tm.Id -ErrorAction SilentlyContinue) -eq $null })
  }
  Stop-Process -Id $p.Id; Rest 500
  # Windows has Alt+Tab again. Escape closes it without going anywhere.
  Down 0x12; Tap 0x09; Rest 700; $s = New-Object System.Text.StringBuilder 100; [void][U]::GetClassName([U]::GetForegroundWindow(), $s, 100); Tap 0x1B; Up 0x12; Rest 300
  Check "Windows has Alt+Tab again afterwards ($s)" ($s.ToString() -match 'XamlExplorerHostIslandWindow|MultitaskingView|TaskSwitcher')
} finally {
  foreach ($v in 0x12, 0x11, 0x10) { [U]::keybd_event($v, 0, 2, $zero) }
  if (-not $p.HasExited) { Stop-Process -Id $p.Id }
  if ($w -and -not $w.HasExited) { Stop-Process -Id $w.Id }
  if ($tm -and -not $tm.HasExited) { Stop-Process -Id $tm.Id }
  $waits | Where-Object { $_ -and -not $_.HasExited } | Stop-Process
  foreach ($key in 'Run', 'Explorer\StartupApproved\Run') { Remove-ItemProperty "HKCU:\Software\Microsoft\Windows\CurrentVersion\$key" 'HarbourTest' -ErrorAction SilentlyContinue }
  [System.Windows.Forms.Cursor]::Position = $old; $f.Close()
}
"$script:bad failed"

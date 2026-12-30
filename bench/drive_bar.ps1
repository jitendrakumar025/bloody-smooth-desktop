# Uses the bar as a person would, with the real pointer, over a plain backdrop and with a folder window of its own.
# Close all other folder windows first: with two of them, a click on File Explorer goes to the next one, and three checks fail.
# Puts the pointer back afterwards. Pictures only show the backdrop. -Apps is how many apps the bar shows.
param([string]$Exe, [string]$Dir, [int]$Apps)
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
  [DllImport("user32")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32")] public static extern void mouse_event(uint f, int x, int y, int d, IntPtr e);
  [DllImport("user32")] public static extern bool FlashWindowEx(ref F f);
  [DllImport("user32")] public static extern bool GetLastInputInfo(ref LI l);
  public static uint Idle() { LI l = new LI(); l.size = 8; GetLastInputInfo(ref l); return (uint)Environment.TickCount - l.time; }
}
'@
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
$f.Bounds = New-Object System.Drawing.Rectangle $wa.Left, ($wa.Bottom - 380), $wa.Width, 380
$f.add_Paint({ param($s, $e) $b = New-Object System.Drawing.Drawing2D.LinearGradientBrush $s.ClientRectangle, ([System.Drawing.Color]::FromArgb(34, 60, 110)), ([System.Drawing.Color]::FromArgb(170, 70, 120)), 0; $e.Graphics.FillRectangle($b, $s.ClientRectangle); $e.Graphics.DrawString('Test window of Bloody Smooth. It closes by itself.', $s.Font, [System.Drawing.Brushes]::White, 20, 124) })
$old = [System.Windows.Forms.Cursor]::Position
$env:BLOODY_SMOOTH_HOME = Join-Path $env:TEMP 'bloody-smooth-drive'
$kept = "$env:BLOODY_SMOOTH_HOME\apps.txt"
if (Test-Path $kept) { Remove-Item $kept }
$folder = Start-Process $Exe -ArgumentList '--files', "`"$PSScriptRoot\sample`"" -PassThru
Rest 900
$win = Mine $folder.Id $none $none $true
$f.Show()
if (-not (Test-Path $Exe)) { "FAIL  $Exe is not there"; if ($f) { $f.Close() }; exit 1 }
$p = Start-Process $Exe -PassThru
try {
  Check 'the folder window is there' ($win -ne $zero)
  Check 'the bar opens' (Until 4000 { (Mine $p.Id $none 'Bloody Smooth bar' $true) -ne $zero })
  Rest 1200
  $r = Rect (Mine $p.Id $none 'Bloody Smooth bar' $true)
  $y = $r.T + [int](23 * $k)
  $first = $r.Rt - [int]((25 + 42 * $Apps - 42) * $k)
  $second = $first + [int](42 * $k)
  Shot 'bar-1-start'
  Go $first $y
  $peek = Peek; Check 'hovering an app shows a preview' ($peek -ne $zero)
  # With a wrong count the clicks below would land on somebody's app.
  if ($peek -eq $zero) { throw '1 failed: -Apps is not the number of apps on the bar' }
  Rest 300; Shot 'bar-2-preview'
  if ([U]::GetForegroundWindow() -eq $win) { Press 2 4; Check 'a click puts the front window away' (Until 1500 { [U]::IsIconic($win) }); Rest 300 }
  Press 2 4
  Check 'a click brings the window to the front' (Until 1500 { [U]::GetForegroundWindow() -eq $win -and -not [U]::IsIconic($win) })
  Rest 400; Shot 'bar-3-front'; Press 2 4
  Check 'another click puts it away' (Until 1500 { [U]::IsIconic($win) })
  Go ($r.L + 50) ($r.T - 250); Rest 600
  Check 'the preview goes away with the pointer' ((Mine $p.Id 'BloodySmoothPeek' $none $true) -eq $zero)
  $fl = New-Object U+F; $fl.size = [System.Runtime.InteropServices.Marshal]::SizeOf($fl); $fl.h = $win; $fl.how = 3; $fl.n = 3; [void][U]::FlashWindowEx([ref]$fl)
  Rest 1300; Shot 'bar-4-attention'
  Go $first $y; Rest 100; [U]::mouse_event(2, 0, 0, 0, $zero); Rest 60
  for ($i = 1; $i -le 10; $i++) { [void][U]::SetCursorPos($first + [int]($i * 4.4 * $k), $y); [U]::mouse_event(1, 0, 0, 0, $zero); Rest 25 }
  Shot 'bar-5-drag'; [U]::mouse_event(4, 0, 0, 0, $zero); Rest 400
  $order = @(if (Test-Path $kept) { Get-Content $kept })
  Check 'dragging moves an app and is remembered' ($order.Count -ge 2 -and $order[1] -like 'explorer*')
  Check 'dragging does not count as a click' ([U]::IsIconic($win))
  Go ($r.L + 50) ($r.T - 250); Rest 500
  Go $second $y; $q = Rect (Peek)
  Go ($q.L + [int](100 * $k)) ($q.T + [int](90 * $k)); Rest 500
  Check 'the preview stays while the pointer is on it' ((Mine $p.Id 'BloodySmoothPeek' $none $true) -ne $zero)
  Press 2 4
  Check 'a click on the preview opens its window' (Until 1500 { [U]::GetForegroundWindow() -eq $win -and -not [U]::IsIconic($win) })
  if ([U]::GetForegroundWindow() -ne $win) { throw '1 failed: that was not the window of the test, so nothing is closed' }
  Go $second $y; $q = Rect (Peek)
  Go ($q.Rt - [int](22 * $k)) ($q.T + [int](22 * $k)); Rest 150; Press 2 4
  Check 'the cross on the preview closes its window' (Until 2000 { -not [U]::IsWindow($win) })
  Go ($r.L + [int](60 * $k)) $y; Press 8 16
  Check 'a right click opens the menu' (Until 1500 { (Mine $p.Id '#32768' $none $true) -ne $zero })
  Rest 300; Shot 'bar-6-menu'
  $q = Rect (Mine $p.Id '#32768' $none $true)
  Go ($q.L + 60) ($q.B - [int](14 * $k)); Rest 150; Press 2 4
  Check 'Quit ends the bar' (Until 3000 { $p.HasExited })
} finally {
  if (-not $p.HasExited) { Stop-Process -Id $p.Id }
  if (-not $folder.HasExited) { Stop-Process -Id $folder.Id }
  [System.Windows.Forms.Cursor]::Position = $old; $f.Close()
}
"$script:bad failed"

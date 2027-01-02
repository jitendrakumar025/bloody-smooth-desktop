# Records the bar while panels and apps open and close, 60 pictures a second, for a look at each frame. -Top has the bar at the top, -Float the panels above it. -Count records nothing and tells how many steps a second there are. -Told opens the panels by the messages of the hot keys, without a key, so another bar that runs does not get them. -Hide has the bar go over the edge and come back.
param([string]$Exe, [string]$Dir, [switch]$Top, [switch]$Float, [switch]$Count, [switch]$Told, [switch]$Hide)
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
  [DllImport("user32")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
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
$f.Bounds = New-Object System.Drawing.Rectangle $wa.Left, $wa.Top, $wa.Width, $wa.Height
$f.add_Paint({ param($s, $e) $b = New-Object System.Drawing.Drawing2D.LinearGradientBrush $s.ClientRectangle, ([System.Drawing.Color]::FromArgb(34, 60, 110)), ([System.Drawing.Color]::FromArgb(170, 70, 120)), 0; $e.Graphics.FillRectangle($b, $s.ClientRectangle); $e.Graphics.DrawString('Test window of Bloody Smooth. It closes by itself.', $s.Font, [System.Drawing.Brushes]::White, 20, 124) })
$old = [System.Windows.Forms.Cursor]::Position
$env:BLOODY_SMOOTH_HOME = Join-Path $env:TEMP "bloody-smooth-drive-glide"
if (Test-Path $env:BLOODY_SMOOTH_HOME) { Remove-Item $env:BLOODY_SMOOTH_HOME -Recurse }
[void](New-Item -ItemType Directory $env:BLOODY_SMOOTH_HOME); "name=Ada`ntheme=0`nat_top=$([int][bool]$Top)`nfloating_panels=$([int][bool]$Float)`nhide=$([int][bool]$Hide * 2)" | Set-Content "$env:BLOODY_SMOOTH_HOME\settings.txt" -Encoding ASCII
function Bar { Mine $p.Id $none 'Bloody Smooth bar' $true }
function IsOpen { $q = Rect (Bar); ($q.B - $q.T) -gt 150 * $k }
function Keys($s) { if ([U]::GetForegroundWindow() -ne (Bar)) { Check "the panel has the keyboard before '$s'" $false; return }; [System.Windows.Forms.SendKeys]::SendWait($s); Rest 200 }
function Chord($a, $b) { [U]::keybd_event($a, 0, 0, $zero); Rest 30; [U]::keybd_event($b, 0, 0, $zero); Rest 30; [U]::keybd_event($b, 0, 2, $zero); Rest 30; [U]::keybd_event($a, 0, 2, $zero); Rest 350 }
function WinV { Chord 0x5B 0x56 }
function AltSpace { Chord 0x12 0x20 }
# A place on a panel that is W points wide.
function Hit($x, $y, $W) { $q = Rect (Bar); Go (($q.L + $q.Rt) / 2 - [int](($W / 2 - $x) * $k)) ($q.T + [int]($y * $k)); Press 2 4; Rest 200 }
function Back { [U]::GetForegroundWindow() -eq $f.Handle }
function Has($s) { Until 1000 { (Get-Content "$env:BLOODY_SMOOTH_HOME\settings.txt" -ErrorAction SilentlyContinue) -contains $s } }
$env:BLOODY_SMOOTH_TEST_PID = "$PID"; $env:BLOODY_SMOOTH_SILENT = '1'
function Win { [U]::keybd_event(0x5B, 0, 0, $zero); Rest 30; [U]::keybd_event(0x5B, 0, 2, $zero) }
$p = $null; $rec = $null
try {
  $f.Show(); $f.Activate(); Rest 400
  $p = Start-Process $Exe -PassThru; [void](Until 5000 { (Bar) -ne $zero }); Rest 1500
  $q = Rect (Bar); $y = ($q.T + $q.B) / 2; "bar $($q.L) $($q.T) $($q.Rt) $($q.B)"
  $h0 = [int](($wa.Height) / 2) * 2
  if ($Count) { $env:BLOODY_SMOOTH_TEST_STEPS = "$Dir\steps.txt"; Stop-Process -Id $p.Id; $p = Start-Process $Exe -PassThru; Rest 2500 } else {
  $i = New-Object Diagnostics.ProcessStartInfo 'ffmpeg', "-y -loglevel error -f gdigrab -framerate 60 -draw_mouse 0 -offset_x $($wa.Left) -offset_y $($wa.Top) -video_size $($wa.Width)x$h0 -i desktop -t 24 -c:v libx264 -preset ultrafast -qp 12 `"$Dir\glide.mkv`""
  $i.UseShellExecute = $false; $i.CreateNoWindow = $true; $rec = [Diagnostics.Process]::Start($i); Rest 1200 }
  $c = [Diagnostics.Stopwatch]::StartNew(); function Mark($s) { "{0,6} {1}" -f $c.ElapsedMilliseconds, $s }
  if ($Hide) {
    $mid = ($wa.Left + $wa.Right) / 2; $edge = if ($Top) { $wa.Top } else { $wa.Bottom - 1 }
    foreach ($i in 1..4) { Mark 'comes'; Go $mid $edge; Rest 1200; Check 'the bar is there' ((Bar) -ne $zero); Mark 'goes'; Go $mid ($wa.Top + $wa.Height / 2); Check 'the bar is gone' (Until 4000 { (Bar) -eq $zero }); Rest 300 }
    Go $mid $edge; Rest 1200
  } elseif ($Told) {
    function Tell($n, $ms) { [void][U]::PostMessage((Bar), 0x8008, [IntPtr]$n, $zero); Rest $ms }
    foreach ($one in @('Start', 9), @('home', 11), @('quick', 10), @('search', 13)) { Mark $one[0]; Tell $one[1] 900; Check "$($one[0]) is open" (IsOpen); Mark 'closes'; Tell $one[1] 800; Check 'closed' (-not (IsOpen)) }
    Mark 'Start and at once home'; Tell 9 60; Tell 11 900; Check 'open' (IsOpen); Mark 'closes and at once opens again'; Tell 11 90; Tell 11 900; Check 'open' (IsOpen); Tell 11 800; Check 'closed' (-not (IsOpen))
  } else {
  Mark 'Start'; Win; Rest 900; Check 'open' (IsOpen); Mark 'closes'; [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Rest 900; Check 'closed' (-not (IsOpen))
  Mark 'home'; Chord 0x5B 0x4E; Rest 700; Check 'open' (IsOpen); Mark 'closes'; [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Rest 900
  Mark 'quick'; Chord 0x5B 0x41; Rest 700; Check 'open' (IsOpen); Mark 'closes'; [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Rest 900
  Mark 'search'; AltSpace; Rest 600; Check 'open' (IsOpen); Mark 'types'; Keys 'calc'; Rest 600; Mark 'closes'; Keys '{ESC}'; Rest 200; if (IsOpen) { Keys '{ESC}' }; Rest 600
  Mark 'Start and at once home'; Win; Rest 60; Chord 0x5B 0x4E; Rest 700; [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Rest 800 }
  Mark 'an app'; $w = New-Object System.Windows.Forms.Form; $w.Text = 'Harbour plan'; $w.StartPosition = 'Manual'; $w.Left = 300; $w.Top = 200; $w.TopMost = $true; $w.Show(); Rest 1500; Mark 'closes'; $w.Close(); Rest 1200
  $r = Rect (Bar); # New figures and what plays can make it a little wider or narrower.
  "bar $($r.L) $($r.T) $($r.Rt) $($r.B)"; Check 'the bar is at its place' ($r.T -eq $q.T -and $r.B -eq $q.B -and [math]::Abs($r.L + $r.Rt - $q.L - $q.Rt) -le 2)
  if ($rec) { [void]$rec.WaitForExit(20000) } else { foreach ($l in Get-Content "$Dir\steps.txt") { $a = $l.Split(' '); "$($a[0]) steps of $($a[1]) px in $($a[2]) ms, longest gap $([math]::Round($a[3] / 1000, 1)) ms, painting $([math]::Round($a[4] / 1000, 1)) ms each" } }
  $x = Get-Process -Id $p.Id; "private $([math]::Round($x.PrivateMemorySize64/1MB,1)) MB, in RAM $([math]::Round($x.WorkingSet64/1MB,1)) MB, handles $($x.HandleCount), processor $([math]::Round($x.TotalProcessorTime.TotalMilliseconds)) ms"
} finally {
  if ($rec -and -not $rec.HasExited) { $rec.Kill() }
  if ($p -and -not $p.HasExited) { Stop-Process -Id $p.Id }
  [System.Windows.Forms.Cursor]::Position = $old; $f.Close()
}
"$script:bad failed"

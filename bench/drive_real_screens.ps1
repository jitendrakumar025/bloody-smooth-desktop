# Checks the bars on the two real screens that are connected. Only the main one is covered by the test window.
param([string]$Exe, [string]$Dir, [switch]$Hide)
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
$env:BLOODY_SMOOTH_HOME = Join-Path $env:TEMP "bloody-smooth-drive-sides"
if (Test-Path $env:BLOODY_SMOOTH_HOME) { Remove-Item $env:BLOODY_SMOOTH_HOME -Recurse }
[void](New-Item -ItemType Directory $env:BLOODY_SMOOTH_HOME); "name=Ada`ntheme=0`nat_top=$([int][bool]$Top)`ntray=0`ndisk=0`nmemory=0`nprocessor=0`nhide=$(2 * [int][bool]$Hide)`nmagnify=0" | Set-Content "$env:BLOODY_SMOOTH_HOME\settings.txt" -Encoding ASCII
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
$pages = 'HSSSMSHSMMMM', 'HSMMMMHSSSM', 'HSMMMMMHMWSSSSSSSSMSMSMHMMSSS', 'HSSMSSSHSHSMHM', 'HSSMHSMHW', 'HMSSMMMHM', 'HMMMMMMMHSSSSSSSSSSSSSW', 'HMSW', 'HWMMHWS', 'HSWM'
function Page($i) { Hit 100 (84 + 40 * $i) 880; $script:page = $i }
# A row of the page, at x.
function Row($i, $x = 300) {
  $y = 68; $t = $pages[$script:page]
  for ($j = 0; $j -lt $i; $j++) { $y += switch ($t[$j]) { 'H' { if ($j) { 40 } else { 28 } } 'S' { 50 } 'M' { 62 } 'W' { 34 } } }
  # What is further down is scrolled to first.
  $all = 0; foreach ($c in $t.ToCharArray()) { $all += switch ($c) { 'H' { 40 } 'S' { 50 } 'M' { 62 } 'W' { 34 } } }; $all -= 12
  $q = Rect (Bar); Go (($q.L + $q.Rt) / 2) ($q.T + 300 * $k); for ($n = 0; $n -lt 12; $n++) { [U]::mouse_event(0x800, 0, 0, 120, $zero); Rest 10 }; Rest 60; $n = 0
  if ($y -gt 540) { while ($y -gt 500 -and $n -lt 12) { [U]::mouse_event(0x800, 0, 0, -120, $zero); Rest 20; $n++; $y -= 80 }; $y += 80 * $n - [math]::Min(80 * $n, [math]::Max($all - 6 - 538, 0)); Rest 80 }
  Hit $x ($y + 22) 880
}
function Settings { $q = Rect (Bar); Go ($q.L + 60) ($q.B - [int](23 * $k)); Press 8 16; Rest 300; [System.Windows.Forms.SendKeys]::SendWait('{DOWN}{ENTER}'); Rest 400 }
function Pixel($x, $y) { $b = New-Object System.Drawing.Bitmap 1, 1; [System.Drawing.Graphics]::FromImage($b).CopyFromScreen([int]$x, [int]$y, 0, 0, $b.Size); $b.GetPixel(0, 0) }
function Light { $q = Rect (Bar); (Pixel (($q.L + $q.Rt) / 2 + 60 * $k) ($q.T + 12 * $k)).GetBrightness() }
function Wide { $q = Rect (Bar); [int](($q.Rt - $q.L) / $k) }
function Files { Get-Process ([IO.Path]::GetFileNameWithoutExtension($Exe)) -ErrorAction SilentlyContinue | Where-Object { $_.Id -ne $p.Id -and $_.Path -eq $Exe } }
$env:BLOODY_SMOOTH_TEST_PID = "$PID"
function There { (Bar) -ne $zero }
function Edge { Mine $p.Id 'BloodySmoothEdge' $none $true }
function Order { ((Get-Content "$env:BLOODY_SMOOTH_HOME\settings.txt" -ErrorAction SilentlyContinue) -match '^islands=') -replace 'islands=', '' -replace ' (clock|network|desktop|tray)\b', '' }
# Moves with the button held, in steps, from one place to another on the bar.
function Pull($x0, $x1, $y, [switch]$Hold) {
  Go $x0 $y; [U]::mouse_event(2, 0, 0, 0, $zero); Rest 40
  for ($i = 1; $i -le 12; $i++) { [void][U]::SetCursorPos([int]($x0 + ($x1 - $x0) * $i / 12), $y); [U]::mouse_event(1, 0, 0, 0, $zero); Rest 25 }
  if (-not $Hold) { [U]::mouse_event(4, 0, 0, 0, $zero); Rest 300 }
}
$env:BLOODY_SMOOTH_SILENT = '1'
function Label { $h = Mine $p.Id 'BloodySmoothName' $none $true; $h -ne $zero }
function Sounds { @(Files).Count -gt 0 }

Add-Type 'using System; using System.Runtime.InteropServices; public class V { public struct R { public int L, T, Rt, B; } [DllImport("user32")] public static extern uint GetDpiForWindow(IntPtr h); [DllImport("user32")] public static extern IntPtr MonitorFromWindow(IntPtr h, uint f); public struct MI { public int size; public R all, work; public uint how; } [DllImport("user32")] public static extern bool GetMonitorInfo(IntPtr m, ref MI i); [DllImport("user32")] public static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int w, int t, uint f); }'
function Two { Mine $p.Id $none 'Bloody Smooth bar 2' $true }
function Scale($h) { [V]::GetDpiForWindow($h) / 96 }
function High($h) { $q = Rect $h; ($q.B - $q.T) / (Scale $h) }
function Width($h) { $q = Rect $h; [int](($q.Rt - $q.L) / (Scale $h)) }
function Work($h) { $i = New-Object V+MI; $i.size = 40; [void][V]::GetMonitorInfo([V]::MonitorFromWindow($h, 2), [ref]$i); $i }
function At($h, $x) { $q = Rect $h; $z = Scale $h; Go ([int]($q.L + $x * $z)) ([int]($q.B - 23 * $z)) }
function Placed($h) { $q = Rect $h; $i = (Work $h).work; $z = Scale $h; [math]::Abs(($q.L + $q.Rt) / 2 - ($i.L + $i.Rt) / 2) -lt 3 -and [math]::Abs($i.B - $q.B - 8 * $z) -le 1.5 }
# A picture of our own window only.
function Of($h, $name) { $q = Rect $h; $m = New-Object System.Drawing.Bitmap ($q.Rt - $q.L), ($q.B - $q.T); [System.Drawing.Graphics]::FromImage($m).CopyFromScreen($q.L, $q.T, 0, 0, $m.Size); $m.Save("$Dir\$name.png") }
$g = New-Object System.Windows.Forms.Form; $g.Text = 'Harbour notes'; $g.StartPosition = 'Manual'; $g.TopMost = $true; $g.Bounds = New-Object System.Drawing.Rectangle ($wa.Left + 200), ($wa.Top + 420), 360, 200
Add-Content "$env:BLOODY_SMOOTH_HOME\settings.txt" "`napps_here=1"
$f.Show(); $f.Activate(); $g.Show(); Go ($f.Left + 100) ($f.Top + 300); Press 2 4
$p = Start-Process $Exe -PassThru
try {
  Check 'each screen has a bar' (Until 5000 { (Bar) -ne $zero -and (Two) -ne $zero }); if ((Two) -eq $zero) { return }; Rest 2000
  foreach ($h in (Bar), (Two)) { $i = (Work $h).all; "screen $($i.L) $($i.T) $($i.Rt) $($i.B), scale $(Scale $h), bar $(Width $h) wide and $([math]::Round((High $h), 1)) high" }
  Check 'they are on different screens' ((Work (Bar)).all.L -ne (Work (Two)).all.L); Check 'the first is in its place' (Placed (Bar)); Check 'the second, too' (Placed (Two)); Of (Bar) 'real-1'; Of (Two) 'real-2'
  At (Two) 30; Press 2 4; Check 'a panel opens on the second screen' (Until 1500 { (High (Two)) -gt 200 }); Check 'only there' ((High (Bar)) -lt 60); Rest 500; Check 'it is in its place' (Placed (Two)); Of (Two) 'real-3'
  At (Bar) 30; Press 2 4; Check 'a click on the main screen moves it there' (Until 1500 { (High (Bar)) -gt 200 -and (High (Two)) -lt 60 }); Rest 400; [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Rest 300; Check 'Escape closes it' ((High (Bar)) -lt 60)
  $q = Rect (Two); Go ([int](($q.L + $q.Rt) / 2)) ([int]($q.T - 300)); AltSpace; Check 'the search opens on the second screen' (Until 1500 { (High (Two)) -gt 100 }); Rest 300; Of (Two) 'real-4'; [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Rest 400
  $l = Width (Bar); $r = Width (Two); $i = (Work (Two)).work; [void][V]::SetWindowPos($g.Handle, $zero, $i.L + 200, $i.T + 200, 0, 0, 0x15); $ok = Until 4000 { (Width (Bar)) -eq $l - 42 -and (Width (Two)) -eq $r + 42 }
  Check "a window that Windows moves takes its app along ($l $r, then $(Width (Bar)) $(Width (Two)))" $ok
  $x = Get-Process -Id $p.Id; $a = $x.TotalProcessorTime.TotalMilliseconds; Rest 10000; $x.Refresh(); "at rest with two bars: $([math]::Round(($x.TotalProcessorTime.TotalMilliseconds - $a) / 10000 / [Environment]::ProcessorCount * 100, 3)) % processor, private $([math]::Round($x.PrivateMemorySize64/1MB,1)) MB"
} finally {
  if (-not $p.HasExited) { Stop-Process -Id $p.Id }
  [System.Windows.Forms.Cursor]::Position = $old; $g.Close(); $f.Close()
  "$script:bad failed"
}

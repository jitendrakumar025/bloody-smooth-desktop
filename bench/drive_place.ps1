# Drives the bar at the top, its going away, and the dragging of islands. -Part top, hide or drag.
param([string]$Exe, [string]$Dir, [int]$Apps, [ValidateSet('top', 'hide', 'drag')][string]$Part = 'top')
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
$env:BLOODY_SMOOTH_HOME = Join-Path $env:TEMP "bloody-smooth-drive-place-$Part"
if (Test-Path $env:BLOODY_SMOOTH_HOME) { Remove-Item $env:BLOODY_SMOOTH_HOME -Recurse }
[void](New-Item -ItemType Directory $env:BLOODY_SMOOTH_HOME); "name=Ada`ntheme=0`nat_top=$([int]($Part -eq 'top'))`nhide=$(if ($Part -eq 'hide') { 2 } else { 0 })" | Set-Content "$env:BLOODY_SMOOTH_HOME\settings.txt" -Encoding ASCII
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
function Order { ((Get-Content "$env:BLOODY_SMOOTH_HOME\settings.txt" -ErrorAction SilentlyContinue) -match '^islands=') -replace 'islands=', '' -replace ' (clock|screen-time|github|wallpaper|network|desktop|tray)\b', '' }
# Moves with the button held, in steps, from one place to another on the bar.
function Pull($x0, $x1, $y, [switch]$Hold) {
  Go $x0 $y; [U]::mouse_event(2, 0, 0, 0, $zero); Rest 40
  for ($i = 1; $i -le 12; $i++) { [void][U]::SetCursorPos([int]($x0 + ($x1 - $x0) * $i / 12), $y); [U]::mouse_event(1, 0, 0, 0, $zero); Rest 25 }
  if (-not $Hold) { [U]::mouse_event(4, 0, 0, 0, $zero); Rest 300 }
}
$f.Show(); $f.Activate(); Go ($f.Left + 100) ($f.Top + 400); Press 2 4
if (-not (Test-Path $Exe)) { "FAIL  $Exe is not there"; if ($f) { $f.Close() }; exit 1 }
$p = Start-Process $Exe -PassThru
try {
  if ($Part -ne 'hide') { [void](Until 4000 { There }); Rest 1000 }
  if ($Part -eq 'top') {
    $q = Rect (Bar); Check 'the bar is at the top' ([math]::Abs($q.T - $wa.Top - 8 * $k) -le 1); Shot 'top-0'; $y = $q.T + 23 * $k; $w0 = Wide
    Go ($q.L + 60 * $k) $y; Press 8 16; Rest 300; Shot 'top-1-menu'; [System.Windows.Forms.SendKeys]::SendWait('{DOWN}{ENTER}'); Rest 500; Check 'the settings open below it' (IsOpen); $r = Rect (Bar); Check 'the bar stays where it is' ($r.T -eq $q.T); Shot 'top-2-settings'
    # The panel begins below the bar; the cross is at its corner.
    $h = $r.B - $r.T; $down = $h / $k - 620; Go (($r.L + $r.Rt) / 2 + (440 - 32) * $k) ($r.T + ($down + 34) * $k); Press 2 4; Rest 400; Check 'a click finds the cross' (-not (IsOpen))
    AltSpace; Rest 200; Keys 'calc'; Rest 500; Shot 'top-3-search'; Check 'quick search' (IsOpen); Keys '{ESC}'; Rest 200
    WinV; Shot 'top-4-clips'; Check 'clipboard list' (IsOpen); Keys '{ESC}'; Rest 200
    $q = Rect (Bar); Go ($q.L + ($q.Rt - $q.L) * 0.72) $y; Press 2 4; Rest 500; Check 'home panel' (IsOpen); Shot 'top-5-home'; Check 'grows down' ((Rect (Bar)).T -eq $q.T); Keys '{ESC}'; Rest 300
    $q = Rect (Bar); $s = $q.Rt - (25 + 42 * $Apps + 27) * $k; Go $s $y; Press 2 4; Rest 700; Check 'Start' (IsOpen); Shot 'top-6-start'; Keys '{ESC}'; Rest 300
    $q = Rect (Bar); Go ($q.L + ($q.Rt - $q.L) * 0.46) $y; Press 2 4; Rest 700; Check 'quick settings' (IsOpen); Shot 'top-7-quick'; [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Rest 300
    [U]::keybd_event(0x12, 0, 0, $zero); Rest 30; [U]::keybd_event(9, 0, 0, $zero); [U]::keybd_event(9, 0, 2, $zero); Rest 700; Check 'the window switcher' (IsOpen); [U]::keybd_event(0x1B, 0, 0, $zero); [U]::keybd_event(0x1B, 0, 2, $zero); Rest 60; [U]::keybd_event(0x12, 0, 2, $zero); Rest 400
    Check 'everything closes again' (-not (IsOpen))
    $q = Rect (Bar); for ($i = $Apps; $i -ge 1; $i--) { Go ($q.Rt - (25 + 42 * ($Apps - $i) + 21) * $k) $y; $h = Peek; if ($h -ne $zero) { $r = Rect $h; Check 'previews open below the bar' ($r.T -ge $q.B); break } }
  } elseif ($Part -eq 'hide') {
    Check 'it goes by itself after the start' (Until 6000 { -not (There) -and (Edge) -ne $zero }); $e = Rect (Edge); Check 'a thin line waits at the edge' ($e.B -eq $wa.Bottom -and $e.B - $e.T -le 4)
    $c = ($e.L + $e.Rt) / 2; Go $c ($e.T - 200); Rest 300; Check 'elsewhere it stays away' (-not (There))
    Go $c ($e.T + 1); $w = [Diagnostics.Stopwatch]::StartNew(); $ok = Until 1500 { There }; "back after $($w.ElapsedMilliseconds) ms"; Check 'the edge brings it back' $ok; Rest 400; $q = Rect (Bar); Check 'all of it' ([math]::Abs($wa.Bottom - $q.B - 8 * $k) -le 1); Shot 'hide-1-back'
    Rest 1500; Check 'it stays under the pointer' (There); Go $c ($q.T + 20); Rest 1000; Check 'and while it is used' (There)
    Go $c ($e.T - 300); Check 'then it goes' (Until 2500 { -not (There) })
    [void][U]::SetCursorPos($c, $e.T + 1); [U]::mouse_event(1, 0, 0, 0, $zero); Rest 30; Go $c ($e.T - 200); Rest 500; Check 'passing by does not call it' (-not (There))
    AltSpace; Check 'Alt+Space works while it is away' ((There) -and (Until 800 { [U]::GetForegroundWindow() -eq (Bar) })); Shot 'hide-2-search'; Keys '{ESC}'; Check 'the keyboard goes back' (Until 800 { Back }); Check 'and away again' (Until 2500 { -not (There) })
    WinV; Check 'Win+V too' ((There) -and (IsOpen)); Keys '{ESC}'; Check 'and away once more' (Until 2500 { -not (There) })
    $x = Get-Process -Id $p.Id; $a = $x.TotalProcessorTime.TotalMilliseconds; Rest 5000; $x.Refresh(); "away: $([math]::Round(($x.TotalProcessorTime.TotalMilliseconds - $a) / 5000 / [Environment]::ProcessorCount * 100, 3)) % processor, private $([math]::Round($x.PrivateMemorySize64/1MB,1)) MB"
    Go $c ($e.T + 1); [void](Until 1500 { There }); Rest 400; Settings; $script:page = 2; Page 2; Row 2 660; Check 'when in the way' (Has 'hide=1'); Shot 'hide-3-settings'; Keys '{ESC}'; Go $c ($e.T - 300); Rest 1500; Check 'nothing in the way, so it stays' (There)
    $w = New-Object System.Windows.Forms.Form; $w.Text = 'Harbour plan'; $w.StartPosition = 'Manual'; $w.TopMost = $true; $w.Bounds = New-Object System.Drawing.Rectangle ([int]$c - 300), ($wa.Top + 200), 600, 300; $w.Show(); Rest 1500; Check 'a window elsewhere is no matter' (There)
    $w.Top = $wa.Bottom - 340; $w.Activate(); Check 'a window in the way sends it away' (Until 4000 { -not (There) }); Shot 'hide-4-window'
    $w.WindowState = 'Minimized'; Check 'without it, it comes back' (Until 4000 { There }); $w.WindowState = 'Maximized'; Check 'a maximised one sends it away' (Until 4000 { -not (There) }); $w.Close(); Check 'closed, it comes back' (Until 4000 { There })
  } else {
    $q = Rect (Bar); $y = $q.T + 23 * $k; Shot 'drag-0'
    Go ($q.L + 60) $y; Press 2 4; [void](Until 3000 { @(Files).Count -ge 1 }); Check 'a click still opens the disks' (@(Files).Count -ge 1); Check 'and changes no order' (-not (Order)); Files | Stop-Process; Rest 500; $f.Activate()
    Pull ($q.L + 60) ($q.L + 260) $y -Hold; Shot 'drag-1-held'; [U]::mouse_event(4, 0, 0, 0, $zero); Rest 300; Check "disk after memory ($(Order))" ((Order) -eq 'memory disk processor status pill apps'); Check 'it opened nothing' (@(Files).Count -eq 0 -and -not (IsOpen)); Shot 'drag-2'
    $q = Rect (Bar); Pull ($q.Rt - (25 + 42 * $Apps + 27) * $k) ($q.L + 40) $y; Check "apps first ($(Order))" ((Order) -eq 'apps memory disk processor status pill'); Shot 'drag-3'
    $q = Rect (Bar); Go ($q.L + 27 * $k) $y; Press 2 4; Rest 700; Check 'Start opens where the apps were' (IsOpen); Shot 'drag-4-start'; $r = Rect (Bar)
    Go ($r.Rt - 60 * $k) ($r.B - 23 * $k); Rest 300; Go ($r.Rt - 60 * $k) ($r.B - 23 * $k); Press 2 4; Rest 700; Shot 'drag-5-other'; Check 'an island beside it opens its own panel' ((IsOpen) -and (Until 800 { [U]::GetForegroundWindow() -eq (Bar) })); [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Rest 400
    $n = Order; Stop-Process -Id $p.Id; Rest 400; $p = Start-Process $Exe -PassThru; [void](Until 4000 { There }); Rest 1000; Shot 'drag-6-again'
    $q = Rect (Bar); Go ($q.L + 27 * $k) $y; Press 2 4; Rest 600; Check 'the order is remembered' ((IsOpen) -and (Order) -eq $n); Keys '{ESC}'; Rest 300
    $q = Rect (Bar); Pull ($q.L + 27 * $k) ($q.Rt + 200) $y; Check "and all the way back ($(Order))" ((Order) -eq 'memory disk processor status pill apps')
  }
  if (-not $p.HasExited) { $x = Get-Process -Id $p.Id; "after use: private $([math]::Round($x.PrivateMemorySize64/1MB,1)) MB, handles $($x.HandleCount)" }
} finally {
  if (-not $p.HasExited) { Stop-Process -Id $p.Id }
  Files | Stop-Process
  [System.Windows.Forms.Cursor]::Position = $old; $f.Close()
}
"$script:bad failed"

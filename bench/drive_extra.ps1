# Drives the size setting, floating panels, the space kept for the bar and the colour of the album cover. -Part size, float, space or cover.
param([string]$Exe, [string]$Dir, [int]$Apps, [ValidateSet('size', 'float', 'space', 'cover')][string]$Part = 'size', [switch]$Top)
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
$env:BLOODY_SMOOTH_HOME = Join-Path $env:TEMP "bloody-smooth-drive-extra-$Part"
if (Test-Path $env:BLOODY_SMOOTH_HOME) { Remove-Item $env:BLOODY_SMOOTH_HOME -Recurse }
[void](New-Item -ItemType Directory $env:BLOODY_SMOOTH_HOME); "name=Ada`ntheme=0`nat_top=$([int][bool]$Top)`nfloating_panels=$([int]($Part -eq 'float'))`nspace_kept=0`nevery_screen=$([int]($Part -ne 'space'))" | Set-Content "$env:BLOODY_SMOOTH_HOME\settings.txt" -Encoding ASCII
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
$pages = 'HSSSMSHSMMMM', 'HSMMMMHSSSM', 'HSMMMMMHMWSSSSSSSSMSMSMHMMSSS', 'HSSMSSSHSHSMHM', 'HSSMHSMHW', 'HMSSMMMHM', 'HMMMMMMMHSSSSSSSSSSSSSW', 'HMSW', 'HWMMHWWS', 'HSMSWM'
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
$env:BLOODY_SMOOTH_TEST_SPACE = 30; $env:BLOODY_SMOOTH_TEST_PID = "$PID"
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
  [void](Until 4000 { There }); Rest 1000; $q = Rect (Bar); $h0 = $q.B - $q.T; $w0 = $q.Rt - $q.L; $y = ($q.T + $q.B) / 2
  $t0 = if ($Top) { '-top' } else { '' }
  if ($Part -eq 'size') {
    $real = $k; Shot 'size-1-normal'
    foreach ($s in @(0, 90, 'small', 640), @(2, 110, 'large', 770), @(3, 125, 'larger', 835)) {
      Settings; Check "the settings open before $($s[2])" (IsOpen); $script:page = 0; Row 2 $s[3]; Check "$($s[2]) is kept" (Has "size=$($s[0])"); Shot "size-$($s[0])-settings"; Keys '{ESC}'; Rest 400
      $q = Rect (Bar); $h = $q.B - $q.T; "bar $h px high, $($q.Rt - $q.L) wide"
      # Nothing is made so big that the panels have no room.
      $most = [math]::Max($real, ([System.Windows.Forms.Screen]::PrimaryScreen.Bounds.Height - 48 * $real) / 560); $k = [math]::Min($real * $s[1] / 100, $most)
      Check "the bar is $($s[2])" ([math]::Abs($h - 46 * $k) -le 2); Check 'and at its place' ([math]::Abs($wa.Bottom - $q.B - 8 * $k) -le 2); Shot "size-$($s[0])-bar"
      $y = $q.B - 23 * $k; Go ($q.Rt - (25 + 42 * $Apps) * $k) $y; Press 2 4; Rest 700; Check 'a click finds Start' (IsOpen); $r = Rect (Bar); Check 'which is on the screen' ($r.T -ge $wa.Top); Shot "size-$($s[0])-start"; Keys '{ESC}'; Rest 300
      Chord 0x5B 0x4E; Rest 400; Check 'home panel' (IsOpen); $r = Rect (Bar); Check 'on the screen, too' ($r.T -ge $wa.Top); Shot "size-$($s[0])-home"; Keys '{ESC}'; Rest 300
      Chord 0x5B 0x41; Rest 400; Check 'quick settings' (IsOpen); Shot "size-$($s[0])-quick"; [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Rest 300
      AltSpace; Keys 'calc'; Rest 400; Shot "size-$($s[0])-search"; Keys '{ESC}'; Rest 200
    }
    $q = Rect (Bar); Go ($q.L + 60 * $k) ($q.B - 23 * $k); Press 2 4; [void](Until 5000 { @(Files).Count -ge 1 }); Rest 900
    $h = Mine (Files | Select-Object -First 1).Id 'BloodySmooth' $none $true; $r = Rect $h; Check "a folder window is bigger, too ($($r.Rt - $r.L) px)" ($r.Rt - $r.L -gt 0 -and $r.B -le $wa.Bottom); Files | Stop-Process; Rest 400; $f.Activate()
    Settings; $script:page = 0; Row 2 705; Check 'back to normal' (Has 'size=1'); $k = $real; Keys '{ESC}'; Rest 400; $q = Rect (Bar); Check 'the bar is as before' ($q.B - $q.T -eq $h0)
  } elseif ($Part -eq 'float') {
    # The bar keeps its place, and the panel is above it, or below it at the top.
    function Kept($what) { $r = Rect (Bar); $same = if ($Top) { $r.T -eq $q.T } else { $r.B -eq $q.B }; Check "$what opens" (IsOpen); Check 'the bar keeps its place and width' ($same -and [math]::Abs(($r.Rt - $r.L) - ($q.Rt - $q.L)) -le 40 * $k); Check 'all is on the screen' ($r.T -ge $wa.Top -and $r.B -le $wa.Bottom) }
    $s = $q.Rt - (25 + 42 * $Apps) * $k
    Go $s $y; Press 2 4; Rest 700; Kept 'Start'; Shot "float-1-start$t0"; Keys 'calc'; Rest 400; Keys '{ESC}'; Keys '{ESC}'; Rest 300; Check 'Escape closes it' (-not (IsOpen))
    Go $s $y; Press 2 4; Rest 600; Press 2 4; Rest 500; Check 'a second click on its button closes it' (-not (IsOpen))
    $m = $q.L + ($q.Rt - $q.L) * 0.72; Go $m $y; Press 2 4; Rest 700; Kept 'the home panel'; Shot "float-2-home$t0"; $r = Rect (Bar)
    Go $m $y; Press 2 4; Rest 500; Check 'a click on the pill closes it' (-not (IsOpen))
    Go ($q.L + ($q.Rt - $q.L) * 0.46) $y; Press 2 4; Rest 700; Kept 'quick settings'; Shot "float-3-quick$t0"
    Go $m $y; Press 2 4; Rest 700; Kept 'from there the home panel'; [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Rest 400
    Chord 0x5B 0x42; Rest 500; Shot "float-4-tray$t0"; [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Rest 300; Check 'all closed' (-not (IsOpen))
    if (-not $Top) { Settings; $script:page = 2; Page 2; Row 4; Check 'switched off' (Has 'floating_panels=0'); Keys '{ESC}'; Rest 300; Go $m $y; Press 2 4; Rest 700; Check 'the panel is in the bar again' ((IsOpen) -and (Rect (Bar)).B -eq $q.B); Shot 'float-5-off'; Keys '{ESC}' }
  } elseif ($Part -eq 'space') {
    function Area { $s = New-Object W+R; [void][W]::SystemParametersInfo(0x30, 0, [ref]$s, 0); $s }
    Add-Type 'using System.Runtime.InteropServices; public class W { public struct R { public int L, T, Rt, B; } [DllImport("user32")] public static extern bool SystemParametersInfo(uint a, uint n, out R r, uint f); }'
    $a0 = Area; "work area $($a0.T) to $($a0.B)"; $thick = [int](30 * $k)
    # A window of our own tells what maximised windows do.
    $f.TopMost = $false; $w = New-Object System.Windows.Forms.Form; $w.Text = 'Harbour plan'; $w.WindowState = 'Maximized'; $w.BackColor = 'SteelBlue'; $w.Show(); Rest 800
    Settings; $script:page = 2; Page 2; Row 5 700; Check 'switched on' (Has 'space_kept=1')
    $ok = Until 3000 { $a = Area; ($a0.B - $a.B) + ($a.T - $a0.T) -ge $thick - 2 }; $a = Area; "work area $($a.T) to $($a.B)"; Check 'the work area is smaller by the bar' ($ok -and [math]::Abs(($a0.B - $a.B) + ($a.T - $a0.T) - $thick) -le 2)
    Keys '{ESC}'; Rest 800; $r = Rect (Bar); Check 'the bar stays where it was' ($r.T -eq $q.T -and $r.B -eq $q.B)
    $r = Rect $w.Handle; Check "a maximised window ends before it ($($r.T) to $($r.B))" ([math]::Abs($r.B - $a.B) -le 12 * $k -and [math]::Abs($r.T - $a.T) -le 12 * $k); Shot "space-1$t0"
    # Panels, a second look and the folder window work with the space.
    AltSpace; Check 'the search opens' (Until 800 { [U]::GetForegroundWindow() -eq (Bar) }); Keys '{ESC}'; Rest 300; $r = Rect (Bar); Check 'and the bar is there again' ($r.T -eq $q.T)
    # Hiding always needs no space.
    Settings; Page 2; Row 2 835; Check 'hide always' (Has 'hide=2'); Check 'gives the space back' (Until 3000 { $a = Area; $a.B -eq $a0.B -and $a.T -eq $a0.T }); Row 2 560; Check 'never' (Has 'hide=0'); Check 'and takes it again' (Until 3000 { $a = Area; $a.B -ne $a0.B -or $a.T -ne $a0.T }); Keys '{ESC}'; Rest 300
    # Ended the hard way, Windows has to notice; ended the usual way, the space is back at once.
    Stop-Process -Id $p.Id; $c = [Diagnostics.Stopwatch]::StartNew(); $ok = Until 6000 { $a = Area; $a.B -eq $a0.B -and $a.T -eq $a0.T }; "after a hard end: given back $ok, $($c.ElapsedMilliseconds) ms"
    $p = Start-Process $Exe -PassThru; [void](Until 4000 { There }); Rest 1500; $r = Rect (Bar); Check 'started again the bar is at its place' ($r.T -eq $q.T -and $r.B -eq $q.B); $a = Area; Check 'with its space, and only once' ([math]::Abs(($a0.B - $a.B) + ($a.T - $a0.T) - $thick) -le 2)
    Settings; Page 9; Row 5 820; Check 'Quit ends it' ($p.WaitForExit(3000)); Check 'and the space is back' (Until 2000 { $a = Area; $a.B -eq $a0.B -and $a.T -eq $a0.T }); $w.Close()
  } else {
    $log = Join-Path $env:TEMP 'bloody-smooth-player.txt'; if (Test-Path $log) { Remove-Item $log }
    # The colour of the dots that make up the sign of Start.
    function Accent { $q = Rect (Bar); Pixel ($q.Rt - (25 + 42 * $Apps - 5) * $k) ($y + 5 * $k) }
    Go ($q.L + 10) ($q.T - 300); Rest 300; $c0 = Accent; "before: $($c0.R) $($c0.G) $($c0.B)"; Shot 'cover-0-before'
    $player = Start-Process powershell -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$PSScriptRoot\test_player.ps1`" -Log `"$log`" -Cover -Seconds 70" -WindowStyle Hidden -PassThru
    try {
      Check 'the test player plays' (Until 12000 { (Test-Path $log) -and (Get-Content $log) -eq 'Playing' }); Rest 1500
      $c1 = Accent; "with music: $($c1.R) $($c1.G) $($c1.B)"; Shot 'cover-1-music'; Check 'the colour is that of the cover' ([math]::Abs($c1.GetHue() - $c0.GetHue()) -gt 20)
      Chord 0x5B 0x4E; Rest 500; Shot 'cover-2-home'; Keys '{ESC}'; Rest 300
      Settings; $script:page = 1; Page 1; Row 10; Check 'switched off' (Has 'cover_colour=0'); Shot 'cover-3-settings'; Keys '{ESC}'; Rest 400; $c2 = Accent; Check 'the usual colour is back' ($c2.ToArgb() -eq $c0.ToArgb())
      Settings; Page 1; Row 10; Check 'and on again' (Has 'cover_colour=1'); Keys '{ESC}'; Rest 400; $c3 = Accent; Check 'as is the colour of the cover' ($c3.ToArgb() -eq $c1.ToArgb())
    } finally { if (-not $player.HasExited) { Stop-Process -Id $player.Id } }
    Check 'without music the usual colour is back' (Until 5000 { (Accent).ToArgb() -eq $c0.ToArgb() }); Shot 'cover-4-after'
  }
  if (-not $p.HasExited) { $x = Get-Process -Id $p.Id; "after use: private $([math]::Round($x.PrivateMemorySize64/1MB,1)) MB, handles $($x.HandleCount)" }
} finally {
  if (-not $p.HasExited) { Stop-Process -Id $p.Id }
  Files | Stop-Process
  [System.Windows.Forms.Cursor]::Position = $old; $f.Close()
}
"$script:bad failed"

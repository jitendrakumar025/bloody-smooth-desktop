# Drives the weather with example data. -Real asks Open-Meteo about Oslo instead.
param([string]$Exe, [string]$Dir, [switch]$Real, [switch]$Top, [switch]$Light)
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
$env:BLOODY_SMOOTH_HOME = Join-Path $env:TEMP "bloody-smooth-drive-sky"
if (Test-Path $env:BLOODY_SMOOTH_HOME) { Remove-Item $env:BLOODY_SMOOTH_HOME -Recurse }
[void](New-Item -ItemType Directory $env:BLOODY_SMOOTH_HOME); "name=Ada`ntheme=$([int][bool]$Light)`nat_top=$([int][bool]$Top)`nalt_space=0`ntray=0`ndisk=0`nmemory=0`nprocessor=0" | Set-Content "$env:BLOODY_SMOOTH_HOME\settings.txt" -Encoding ASCII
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
$t = $env:BLOODY_SMOOTH_HOME
if (-not $Real) {
  $env:BLOODY_SMOOTH_TEST_SKY = $t
  $n = Get-Date; $first = $n.Date; $hours = 0..167; $codes = 0, 1, 2, 3, 45, 61, 73, 95; $c = [Globalization.CultureInfo]::InvariantCulture
  $list = { param($make) ($hours | ForEach-Object $make) -join ',' }
  $time = & $list { '"' + $first.AddHours($_).ToString('yyyy-MM-ddTHH:mm') + '"' }
  $deg = & $list { (12 + 6 * [math]::Sin($_ / 24 * 6.283)).ToString('0.0', $c) }
  $code = & $list { $codes[[math]::Floor(($_ - $n.Hour + 240) / 2) % 8] }
  $wet = & $list { ($_ * 7) % 90 }; $day = & $list { [int](($_ % 24) -ge 6 -and ($_ % 24) -lt 18) }
  $dates = (0..6 | ForEach-Object { '"' + $first.AddDays($_).ToString('yyyy-MM-dd') + '"' }) -join ','
  "{`"current_units`":{`"time`":`"iso8601`"},`"current`":{`"time`":`"$($n.ToString('yyyy-MM-ddTHH:mm'))`",`"temperature_2m`":17.2,`"apparent_temperature`":-3.4,`"relative_humidity_2m`":62,`"wind_speed_10m`":14.4,`"weather_code`":2,`"is_day`":1},`"hourly`":{`"time`":[$time],`"temperature_2m`":[$deg],`"weather_code`":[$code],`"precipitation_probability`":[$wet],`"is_day`":[$day]},`"daily`":{`"time`":[$dates],`"weather_code`":[2,61,0,3,73,95,45],`"temperature_2m_max`":[15.1,17.0,19.4,15.0,17.2,9,9],`"temperature_2m_min`":[6.2,-7.0,8.1,9.0,10.4,1,1]}}" | Set-Content "$t\forecast.json" -Encoding ASCII
  '{"results":[{"id":1,"name":"Tidewater","latitude":10.12345,"longitude":-20.5,"admin1":"North Coast","country":"Sampleland"},{"id":2,"name":"Tide\u00f8y","latitude":1.0,"longitude":2.0,"admin1":"Tide\u00f8y","country":"Elsewhere"}]}' | Set-Content "$t\towns.json" -Encoding ASCII
}
if (-not (Test-Path $Exe)) { "FAIL  $Exe is not there"; exit 1 }
$f.Show(); $f.Activate(); Go ($f.Left + 100) ($f.Top + 400); Press 2 4
$p = Start-Process $Exe -PassThru
function Isle($x) { $q = Rect (Bar); $y = if ($Top) { $q.T + 23 * $k } else { $q.B - 23 * $k }; Go ($q.L + $x * $k) $y }
try {
  [void](Until 4000 { There }); Rest 2500; $before = Wide
  $q = Rect (Bar); Go ($q.L + 60 * $k) ($q.T + 23 * $k); Press 8 16; Rest 300; [System.Windows.Forms.SendKeys]::SendWait('{DOWN}{ENTER}'); Rest 400
  if ($Top) { Keys '{ESC}' }
  if (-not $Top) {
    Page 7; Shot 'sky-1-empty'; Row 1 760; Keys $(if ($Real) { 'Oslo' } else { 'ti' }); Rest 200; if (-not $Real) { Keys 'de' }; Rest $(if ($Real) { 3000 } else { 900 }); Shot 'sky-2-found'
    if (-not $Real) { Row 3 808; Check 'a click takes the second town' (Until 1500 { (Get-Content "$t\settings.txt" -Encoding UTF8) -match "^town=Tide.y`tElsewhere`t1.00,2.00$" }); Rest 300; Shot 'sky-3-chosen'
      Row 1 800; Check 'and it can be removed' (Has 'town='); Row 1 760; Keys 'tide'; Rest 900 }
    Keys '{ENTER}'; Check 'Enter takes the first town' (Until 1500 { (Get-Content "$t\settings.txt") -match $(if ($Real) { '^town=Oslo\t' } else { "^town=Tidewater`tNorth Coast, Sampleland`t10.12,-20.50$" }) })
    Row 2 810; Check 'Fahrenheit' (Has 'fahrenheit=1'); Shot 'sky-4-fahrenheit'; Row 2 760; Check 'and Celsius' (Has 'fahrenheit=0')
    Keys '{ESC}'; Rest $(if ($Real) { 3000 } else { 800 }); Check "the island got wider ($before, $(Wide))" ((Wide) -gt $before + 50 -and (Wide) -lt $before + 85); Shot 'sky-5-bar'
    $c = [Diagnostics.Stopwatch]::StartNew(); Isle 30; Press 2 4; Check 'a click on it opens the weather' (Until 1500 { IsOpen }); "after $($c.ElapsedMilliseconds) ms"; Rest 500; Shot 'sky-6-panel'
    $q = Rect (Bar); Check "its height ($(($q.B - $q.T) / $k))" ([math]::Abs(($q.B - $q.T) / $k - 426) -lt 3)
    Isle 30; Press 2 4; Rest 400; Check 'a click on it closes it' (-not (IsOpen))
    Isle 30; Press 2 4; Rest 500; Isle 90; Press 2 4; Rest 600; Check 'a click beside it opens the quick settings instead' (IsOpen); Shot 'sky-7-quick'; [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Rest 400
    Isle 30; Press 2 4; Rest 500; [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Rest 300; Check 'Escape closes it' (-not (IsOpen)); Check 'the keyboard goes back' (Until 800 { Back })
  }
  $x = Get-Process -Id $p.Id; "after use: private $([math]::Round($x.PrivateMemorySize64/1MB,1)) MB, handles $($x.HandleCount)"
  $q = Rect (Bar); Go ($q.L + 90 * $k) ($q.T + 23 * $k); Press 8 16; Rest 300; [System.Windows.Forms.SendKeys]::SendWait('{UP}{ENTER}'); Check 'it quits' ($p.WaitForExit(4000))
  # The next start knows the town, and shows the weather without being asked.
  if (-not $Real) {
    "name=Ada`ntheme=$([int][bool]$Light)`nat_top=$([int][bool]$Top)`nalt_space=0`ntray=0`ndisk=0`nmemory=0`nprocessor=0`nclock_alone=1`ntown=Tidewater`tNorth Coast`t10.12,-20.50" | Set-Content "$t\settings.txt" -Encoding ASCII
    $p = Start-Process $Exe -PassThru; [void](Until 4000 { There }); Rest 2500; Isle 30; Press 2 4; Check 'the weather is there after a start' (Until 1500 { IsOpen }); Rest 500; Shot 'sky-8-again'; [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Rest 400
    $q = Rect (Bar); Go ($q.L + 90 * $k) ($q.T + 23 * $k); Press 8 16; Rest 300; [System.Windows.Forms.SendKeys]::SendWait('{UP}{ENTER}'); Check 'it quits' ($p.WaitForExit(4000))
  }
} finally {
  if (-not $p.HasExited) { Stop-Process -Id $p.Id }
  [System.Windows.Forms.Cursor]::Position = $old; $f.Close()
}
"$script:bad failed"

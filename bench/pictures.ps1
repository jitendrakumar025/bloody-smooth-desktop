# Takes the pictures of the README over a drawn backdrop, with made-up weather, music, plans, copies and files, so that
# nothing of the person at the computer is in them: pictures.ps1 -Exe program -Dir folder [-Light] [-Only names].
# Look at each picture before it is shared: quick settings show the name of the network.
param([string]$Exe, [string]$Dir, [switch]$Light, [string[]]$Only)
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
Add-Type 'using System; using System.Runtime.InteropServices; public class V { [DllImport("user32")] public static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int w, int t, uint f); [DllImport("user32")] public static extern bool ShowWindow(IntPtr h, int n); [DllImport("user32")] public static extern bool EndMenu(); [DllImport("user32")] static extern IntPtr FindWindow(string c, string t); [DllImport("user32")] static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l); public static void Esc() { IntPtr m = FindWindow("#32768", null); if (m != IntPtr.Zero) PostMessage(m, 0x100, (IntPtr)0x1B, IntPtr.Zero); } }'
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
$screen = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
$k = [System.Drawing.Graphics]::FromHwnd($zero).DpiX / 96
# The backdrop: hills of colour.
$back = New-Object System.Drawing.Bitmap $screen.Width, $screen.Height; $g = [System.Drawing.Graphics]::FromImage($back); $g.SmoothingMode = 'AntiAlias'
$tone = if ($Light) { @(255, 226, 214), @(196, 214, 240), @(120, 238, 150, 140), @(120, 240, 180, 150), @(130, 170, 170, 220), @(150, 130, 160, 215) } else { @(58, 16, 38), @(18, 24, 62), @(110, 190, 40, 60), @(100, 150, 40, 90), @(120, 70, 40, 110), @(150, 26, 30, 80) }
$ink = { param($c) if ($c.Count -eq 4) { [System.Drawing.Color]::FromArgb($c[0], $c[1], $c[2], $c[3]) } else { [System.Drawing.Color]::FromArgb($c[0], $c[1], $c[2]) } }
$g.FillRectangle((New-Object System.Drawing.Drawing2D.LinearGradientBrush $screen, (& $ink $tone[0]), (& $ink $tone[1]), 60), $screen)
foreach ($i in 0..3) {
  $points = foreach ($x in 0..24) { New-Object System.Drawing.PointF ($screen.Width * $x / 24), ($screen.Height * (0.34 + 0.15 * $i) + [math]::Sin($x / (3.2 + $i) + $i * 1.9) * $screen.Height * 0.09) }
  $path = New-Object System.Drawing.Drawing2D.GraphicsPath; $path.AddCurve([System.Drawing.PointF[]]$points); $path.AddLine($screen.Width, $screen.Height, 0, $screen.Height); $path.CloseFigure()
  $g.FillPath((New-Object System.Drawing.SolidBrush (& $ink $tone[2 + $i])), $path)
}
$f = New-Object System.Windows.Forms.Form
$f.FormBorderStyle = 'None'; $f.StartPosition = 'Manual'; $f.ShowInTaskbar = $false; $f.TopMost = $true; $f.Bounds = $screen; $f.BackgroundImage = $back; $f.Text = 'Backdrop'
$old = [System.Windows.Forms.Cursor]::Position
$t = Join-Path $env:TEMP 'bloody-smooth-drive-pictures'; $env:BLOODY_SMOOTH_HOME = $t
if (Test-Path $t) { Remove-Item $t -Recurse }
[void](New-Item -ItemType Directory $t)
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

function Want($n) { -not $Only -or $Only -contains $n }
function Save($name, $x, $y, $w, $h) { $b = New-Object System.Drawing.Bitmap ([int]$w), ([int]$h); [System.Drawing.Graphics]::FromImage($b).CopyFromScreen([int]$x, [int]$y, 0, 0, $b.Size); $b.Save("$Dir\$name.png"); "$name $($b.Width) x $($b.Height)" }
# The bar with its panel, and some of the backdrop around it.
function Panel($name) { Rest 250; $q = Rect (Bar); $m = [int](28 * $k); $y = [math]::Max(0, $q.T - $m); Save $name ([math]::Max(0, $q.L - $m)) $y ([math]::Min($screen.Width, $q.Rt - $q.L + 2 * $m)) ([math]::Min($screen.Height, $q.B + [int](8 * $k)) - $y) }
# Writes "Home" over the name of the network.
function Hide-Network($name) {
  $m = [System.Drawing.Image]::FromFile("$Dir\$name.png"); $b = New-Object System.Drawing.Bitmap $m; $m.Dispose(); $g = [System.Drawing.Graphics]::FromImage($b); $g.TextRenderingHint = 'AntiAlias'
  $x = [int](99 * $k); $y = [int](77 * $k); $g.FillRectangle((New-Object System.Drawing.SolidBrush $b.GetPixel($x - 4, $y + 6)), $x, $y, [int](86 * $k), [int](17 * $k))
  $g.DrawString('Home', (New-Object System.Drawing.Font 'Segoe UI', ([single](11 * $k)), ([System.Drawing.FontStyle]::Regular), ([System.Drawing.GraphicsUnit]::Pixel)), (New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(170, $(if ($Light) { [System.Drawing.Color]::Black } else { [System.Drawing.Color]::White })))), ($x - 2), $y); $b.Save("$Dir\$name.png")
}
function Window($h, $name) { $q = Rect $h; $m = [int](24 * $k); Save $name ($q.L - $m) ($q.T - $m) ($q.Rt - $q.L + 2 * $m) ($q.B - $q.T + 2 * $m) }
function Shut { for ($i = 0; $i -lt 3 -and (IsOpen); $i++) { if ([U]::GetForegroundWindow() -ne (Bar)) { return }; [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Rest 400 } }

# ---- What the program finds ----
$n = Get-Date; $day = [int]([math]::Floor(($n.Date - [datetime]'1970-01-01').TotalDays)); $utf = New-Object System.Text.UTF8Encoding $false
$theme = [int][bool]$Light
"name=Ada`ntheme=$theme`nupdates=0`nrecent=0`nall_apps=0`nnotifications=0`ncover_colour=0`naccent=5`nscreen_time=1`ngithub=1`ngithub_name=ada`ntray=0`ntown=Tidewater`tNorth Coast`t10.12,-20.50" | Set-Content "$t\settings.txt" -Encoding ASCII
$sys = "$env:WINDIR\System32"
[void](New-Item -ItemType Directory "$t\apps"); $sh = New-Object -ComObject WScript.Shell; $pins = @("explorer`texplorer")
foreach ($a in @('Notepad', "$sys\notepad.exe"), @('Command Prompt', "$sys\cmd.exe"), @('Character Map', "$sys\charmap.exe"), @('Magnifier', "$sys\Magnify.exe"), @('Registry Editor', "$env:WINDIR\regedit.exe"), @('System Information', "$sys\msinfo32.exe"), @('Resource Monitor', "$sys\perfmon.exe"), @('Disk Clean-up', "$sys\cleanmgr.exe"), @('Remote Desktop', "$sys\mstsc.exe")) {
  if (-not (Test-Path $a[1])) { continue }
  $l = $sh.CreateShortcut("$t\apps\$($a[0]).lnk"); $l.TargetPath = $a[1]; $l.Save(); $pins += "$t\apps\$($a[0]).lnk`t$($a[1])"
}
$pins -join "`n" | Set-Content "$t\apps.txt" -Encoding Default
[IO.File]::WriteAllText("$t\home.txt", "t`t1`tBook the ferry`nt`t0`tSend the harbour photos to Grace`nt`t0`tWater the plants`np`t$day`t$([math]::Min(1430, $n.Hour * 60 + $n.Minute + 95))`tTea with Grace`np`t$($day + 1)`t600`tDentist", $utf)
$pack = { param($s) $s.Replace('\', '\\').Replace("`n", '\n').Replace("`t", '\t') }
[IO.File]::WriteAllText("$t\clips.txt", ((@('https://github.com/anomalyco/blood', '#C2263B', "Shopping for Saturday:`nbread, lemons, two candles", 'The ferry leaves at 9:40 from pier 3.', 'ada@example.com') | ForEach-Object { "t`t0`t0`t0`t$(& $pack $_)`n" }) -join ''), $utf)
$env:BLOODY_SMOOTH_SILENT = '1'; $env:BLOODY_SMOOTH_TEST_PID = "$PID"; $env:BLOODY_SMOOTH_TEST_APPS = "$PID"; $env:BLOODY_SMOOTH_TEST_SKY = $t; $env:BLOODY_SMOOTH_TEST_HUB = "$t\hub.html"
$c = [Globalization.CultureInfo]::InvariantCulture; $hours = 0..167; $list = { param($make) ($hours | ForEach-Object $make) -join ',' }
$time = & $list { '"' + $n.Date.AddHours($_).ToString('yyyy-MM-ddTHH:mm') + '"' }; $deg = & $list { (14 - 5 * [math]::Cos(($_ - 3) / 24 * 6.283)).ToString('0.0', $c) }; $code = & $list { @(0, 1, 2, 3, 2, 61, 1, 0)[[math]::Floor($_ / 3) % 8] }
$wet = & $list { ($_ * 7) % 60 }; $sun = & $list { [int](($_ % 24) -ge 6 -and ($_ % 24) -lt 18) }; $dates = (0..6 | ForEach-Object { '"' + $n.Date.AddDays($_).ToString('yyyy-MM-dd') + '"' }) -join ','
"{`"current`":{`"time`":`"$($n.ToString('yyyy-MM-ddTHH:mm'))`",`"temperature_2m`":17.2,`"apparent_temperature`":16.1,`"relative_humidity_2m`":62,`"wind_speed_10m`":14.4,`"weather_code`":2,`"is_day`":1},`"hourly`":{`"time`":[$time],`"temperature_2m`":[$deg],`"weather_code`":[$code],`"precipitation_probability`":[$wet],`"is_day`":[$sun]},`"daily`":{`"time`":[$dates],`"weather_code`":[2,61,0,3,1,2,0],`"temperature_2m_max`":[19,17,20,18,21,20,22],`"temperature_2m_min`":[9,10,8,11,12,10,11]}}" | Set-Content "$t\forecast.json" -Encoding ASCII
$cells = ''; for ($i = 370; $i -ge 0; $i--) { $v = ($i * 37 + $i * $i) % 11; if (-not $i) { $v = 4 } elseif ($i % 6 -eq 0) { $v = 0 }; $cells += "<td tabindex=""0"" data-date=""$($n.AddDays(-$i).ToString('yyyy-MM-dd'))"" id=""day-$i"" data-level=""$([math]::Min(4, [math]::Ceiling($v / 3)))"" class=""ContributionCalendar-day""></td><tool-tip id=""tip-$i"" for=""day-$i"" class=""x"">$(if ($v) { "$v contributions" } else { 'No contributions' }) on some day.</tool-tip>`n" }
"<html>$cells</html>" | Set-Content "$t\hub.html" -Encoding ASCII
@(foreach ($d in 9..0) { $r = 0; foreach ($a in @('explorer', 'File Explorer', 5400), @("$sys\notepad.exe", 'Notepad', 4100), @("$sys\cmd.exe", 'Command Prompt', 900)) { $r++; "$($day - $d)`t$([int]($a[2] * (1 + ($d * $r) % 4) / 2))`t$($a[0])`t$($a[1])" } }) -join "`n" | Set-Content "$t\screen.txt" -Encoding ASCII
$files = "$t\Pictures\Summer 2026\Coast trip\Day 2\North\Harbour"; [void](New-Item -ItemType Directory $files, "$files\Letters", "$files\Maps")
foreach ($i in 0..11) {
  $b = New-Object System.Drawing.Bitmap 640, 420; $g = [System.Drawing.Graphics]::FromImage($b); $g.SmoothingMode = 'AntiAlias'; $r = New-Object System.Drawing.Rectangle 0, 0, 640, 420
  $h = { param($a, $s) [System.Drawing.Color]::FromArgb([int](128 + 110 * [math]::Sin($a) * $s), [int](120 + 80 * [math]::Sin($a + 2.1) * $s), [int](140 + 100 * [math]::Sin($a + 4.2) * $s)) }
  $g.FillRectangle((New-Object System.Drawing.Drawing2D.LinearGradientBrush $r, (& $h ($i * 0.9) 1), (& $h ($i * 0.9 + 1.2) 0.8), 90), $r); $g.FillEllipse([System.Drawing.Brushes]::Moccasin, 90 + $i * 37, 70 + ($i * 53) % 90, 84, 84)
  $p1 = foreach ($x in 0..8) { New-Object System.Drawing.PointF ($x * 80), (290 + 34 * [math]::Sin($x * 0.9 + $i)) }; $path = New-Object System.Drawing.Drawing2D.GraphicsPath; $path.AddCurve([System.Drawing.PointF[]]$p1); $path.AddLine(640, 420, 0, 420); $g.FillPath((New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(150, 20, 30, 60))), $path)
  $b.Save("$files\Harbour $('{0:00}' -f ($i + 1)).jpg", [System.Drawing.Imaging.ImageFormat]::Jpeg)
}
$log = "$t\player.txt"; $more = @()
$f.Show(); $f.Activate(); Go 300 200; Press 2 4
$p = Start-Process $Exe -PassThru
$more += Start-Process powershell -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$PSScriptRoot\test_player.ps1`" -Log `"$log`" -Cover -Title `"Harbour Lights`" -Artist `"The Test Tones`"" -WindowStyle Hidden -PassThru
try {
  [void](Until 4000 { (Bar) -ne $zero }); Rest 4500; Go 300 200
  if (Want 'bar') { Panel 'bar' }
  if (Want 'home') { Chord 0x5B 0x4E; Check 'the home panel opens' (IsOpen); $q = Rect (Bar); Go (($q.L + $q.Rt) / 2 + [int](79 * $k)) ($q.T + [int](245 * $k)); Press 2 4; Panel 'home'; Shut }
  if (Want 'start') { [U]::keybd_event(0x5B, 0, 0, $zero); Rest 40; [U]::keybd_event(0x5B, 0, 2, $zero); Rest 600; Check 'Start opens' (IsOpen); Panel 'start'; Shut }
  if (Want 'search') { AltSpace; Rest 200; if ([U]::GetForegroundWindow() -eq (Bar)) { [System.Windows.Forms.SendKeys]::SendWait('12*7'); Rest 500; Panel 'search' }; Shut }
  if (Want 'quick') { Chord 0x5B 0x41; Check 'the quick settings open' (IsOpen); Panel 'quick'; Hide-Network 'quick'; Shut }
  if (Want 'clips') { WinV; Check 'the list of copies opens' (IsOpen); Panel 'clips'; Shut }
  if (Want 'settings') { $q = Rect (Bar); Go ($q.L + 60) ($q.B - [int](23 * $k)); Press 8 16; Rest 350; [System.Windows.Forms.SendKeys]::SendWait('{DOWN}{ENTER}'); Rest 500; Check 'the settings open' (IsOpen); Hit 100 124 880; Panel 'settings'; Shut }
  if (Want 'tasks') { $w = Start-Process $Exe '--tasks' -PassThru; $more += $w; [void](Until 5000 { $w.Refresh(); $w.MainWindowHandle -ne $zero }); $h = $w.MainWindowHandle; [void][V]::SetWindowPos($h, [IntPtr](-1), 0, 0, 0, 0, 3); Rest 900; $o = Rect $h; Go ($o.L + [int](36 * $k)) ($o.T + [int]((32 + 12 + 44 + 20) * $k)); Press 2 4; Rest 9000; Window $h 'tasks'; Stop-Process -Id $w.Id; Rest 200 }
  if (Want 'files') { $w = Start-Process $Exe "--files `"$files`"" -PassThru; $more += $w; [void](Until 5000 { $w.Refresh(); $w.MainWindowHandle -ne $zero }); $h = $w.MainWindowHandle; Rest 300; [void][V]::ShowWindow($h, 9); [void][V]::SetWindowPos($h, [IntPtr](-1), [int](($screen.Width - 1180 * $k) / 2), [int](30 * $k), [int](1180 * $k), [int](600 * $k), 0); Rest 1800; Window $h 'files' }
} finally {
  foreach ($x in @($p) + $more) { if ($x -and -not $x.HasExited) { Stop-Process -Id $x.Id } }
  [System.Windows.Forms.Cursor]::Position = $old; $f.Close()
}
"$bad failed"

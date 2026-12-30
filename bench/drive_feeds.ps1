# Drives the islands for screen time, GitHub and the wallpaper with example data. -Name reads the real page of a user instead.
param([string]$Exe, [string]$Dir, [string]$Name, [switch]$Top)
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
$env:BLOODY_SMOOTH_HOME = Join-Path $env:TEMP "bloody-smooth-drive-feeds"
if (Test-Path $env:BLOODY_SMOOTH_HOME) { Remove-Item $env:BLOODY_SMOOTH_HOME -Recurse }
[void](New-Item -ItemType Directory $env:BLOODY_SMOOTH_HOME); "name=Ada`ntheme=0`nat_top=$([int][bool]$Top)`ntray=0`ndisk=0`nmemory=0`nprocessor=0`nscreen_time=1`ngithub=1`nwallpaper=1`ngithub_name=$Name`nislands=wallpaper github screen-time status pill apps" | Set-Content "$env:BLOODY_SMOOTH_HOME\settings.txt" -Encoding ASCII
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

$t = $env:BLOODY_SMOOTH_HOME; $today = [int]([math]::Floor(((Get-Date).Date - [datetime]'1970-01-01').TotalDays))
$env:BLOODY_SMOOTH_TEST_WALL = "$t\now.txt"; $env:BLOODY_SMOOTH_TEST_WALLS = "$t\walls"
if (-not $Name) { $env:BLOODY_SMOOTH_TEST_HUB = "$t\hub.html" }
[void](New-Item -ItemType Directory "$t\walls")
for ($i = 0; $i -lt 14; $i++) {
  $b = New-Object System.Drawing.Bitmap 1600, 900; $g = [System.Drawing.Graphics]::FromImage($b)
  $c = { param($n) [System.Drawing.Color]::FromArgb((60 + $n * 47) % 256, (120 + $n * 83) % 256, (200 + $n * 29) % 256) }
  $g.FillRectangle((New-Object System.Drawing.Drawing2D.LinearGradientBrush (New-Object System.Drawing.Rectangle 0, 0, 1600, 900), (& $c $i), (& $c ($i + 3)), 45), 0, 0, 1600, 900); $g.FillEllipse([System.Drawing.Brushes]::White, 700, 350, 200, 200)
  $b.Save("$t\walls\sample$('{0:00}' -f $i).jpg", [System.Drawing.Imaging.ImageFormat]::Jpeg); $b.Dispose()
}
"$t\walls\sample00.jpg" | Set-Content $env:BLOODY_SMOOTH_TEST_WALL -Encoding ASCII -NoNewline
$cells = ''; for ($i = 370; $i -ge 0; $i--) { $d = (Get-Date).AddDays(-$i); $n = if ($i -le 4) { 5 - $i } elseif ($i % 5 -eq 0) { $i % 13 } else { 0 }; $l = [math]::Min(4, [math]::Ceiling($n / 3)); $cells += "<td tabindex=""0"" data-date=""$($d.ToString('yyyy-MM-dd'))"" id=""day-$i"" data-level=""$l"" class=""ContributionCalendar-day""></td><tool-tip id=""tip-$i"" for=""day-$i"" class=""x"">$(if ($n) { "$n contributions" } else { 'No contributions' }) on some day.</tool-tip>`n" }
"<html>$cells</html>" | Set-Content "$t\hub.html" -Encoding ASCII
$lines = foreach ($d in 9..0) { $rank = 0; foreach ($a in @('explorer', 'File Explorer', 5400), @('C:\Windows\System32\notepad.exe', 'Harbour notes', 4100), @('C:\Windows\System32\mspaint.exe', 'Tide charts', 2500), @('C:\Windows\System32\cmd.exe', 'Log book', 900), @('C:\Windows\regedit.exe', 'Cargo list', 600), @('C:\Windows\hh.exe', 'Handbook', 300), @('C:\Windows\System32\msinfo32.exe', 'Ship state', 120), @('C:\Windows\System32\charmap.exe', 'Signals', 45)) { $rank++; "$($today - $d)`t$([int]($a[2] * (1 + ($d * $rank) % 4) / 2))`t$($a[0])`t$($a[1])" } }
($lines -join "`n") + "`n" | Set-Content "$t\screen.txt" -Encoding ASCII
if (-not (Test-Path $Exe)) { "FAIL  $Exe is not there"; exit 1 }
$f.Show(); $f.Activate(); Go ($f.Left + 100) ($f.Top + 400); Press 2 4
$p = Start-Process $Exe -PassThru
function Isle($x) { $q = Rect (Bar); Go ($q.L + $x * $k) ($q.B - 23 * $k) }
function Now { (Get-Content $env:BLOODY_SMOOTH_TEST_WALL -Raw) }
# A place on the open panel, which begins at x points from the left end of the bar.
function On($x, $y) { $q = Rect (Bar); Go ($q.L + $x * $k) ($q.T + $y * $k) }
try {
  [void](Until 4000 { There }); Rest 2500; Shot 'feed-0-bar'
  if ($Top) { $q = Rect (Bar); foreach ($x in 41, 130, 330) { Go ($q.L + $x * $k) ($q.T + 23 * $k); Press 2 4; Check "a panel opens below the bar at $x" (Until 1500 { IsOpen }); Rest 600; $n = Rect (Bar); Check "its height ($([math]::Round(($n.B - $n.T) / $k)))" ([math]::Abs(($n.B - $n.T) / $k - $(@{41 = 448; 130 = 318; 330 = 544}[$x])) -lt 3); Check 'the bar stays where it was' ($n.T -eq $q.T -and $n.L -eq $q.L); Shot "feed-top-$x"; [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Rest 400 }; Go ($q.L + 41 * $k) ($q.T + 23 * $k); Press 2 4; Rest 700; Go ($q.L + 199 * $k) ($q.T + (56 + 92) * $k); Press 2 4; Check 'a click hits the picture' (Until 2000 { (Now) -like '*sample01.jpg' }); return }
  if ($Name) { Isle 130; Press 2 4; Rest 6000; Shot 'feed-real'; "at $(Wide) points"; [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); return }
  Isle 41; Check 'the wallpaper island has a name' (Until 1500 { Label }); $c = [Diagnostics.Stopwatch]::StartNew(); Press 2 4; Check "the wallpaper panel opens" (Until 1500 { IsOpen }); "after $($c.ElapsedMilliseconds) ms"; Rest 700; Shot 'feed-1-walls'
  On 199 92; Rest 200; Press 2 4; Check 'a click puts a picture up' (Until 2000 { (Now) -like '*sample01.jpg' }); Check 'the one before is kept' (Has "wallpaper_before=$t\walls\sample00.jpg"); Rest 500; Shot 'feed-2-chosen'
  [U]::mouse_event(0x800, 0, 0, -360, $zero); Rest 500; Shot 'feed-3-scrolled'
  Isle 41; Press 2 4; Rest 400; Check 'a click on its island closes it' (-not (IsOpen))
  Isle 130; Press 2 4; Check 'the GitHub panel opens' (Until 1500 { IsOpen }); Rest 300; Shot 'feed-4-noname'
  $q = Rect (Bar); $w = ($q.B - $q.T) / $k; Check "its height ($w)" ([math]::Abs($w - 318) -lt 3)
  On 334 235; Press 2 4; Rest 700; Shot 'feed-5-settings'; Keys 'ada-l'; Keys '{ENTER}'; Check 'the name can be typed at once' (Has 'github_name=ada-l'); Keys '{ESC}'; Rest 300; Check 'the settings close' (-not (IsOpen)); Rest 5000; Shot 'feed-6-hub'
  Isle 130; Press 2 4; Rest 500; On 368 121; Rest 200; Shot 'feed-7-hubpanel'; [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Rest 300; Check 'Escape closes it' (-not (IsOpen))
  Isle 330; Press 2 4; Check 'the screen time opens' (Until 1500 { IsOpen }); Rest 600; Shot 'feed-8-time'
  [System.Windows.Forms.SendKeys]::SendWait('{LEFT}'); Rest 300; Shot 'feed-9-yesterday'; [U]::mouse_event(0x800, 0, 0, -120, $zero); Rest 200; Shot 'feed-10-lower'
  Go ($f.Left + 200) ($f.Top + 200); Press 2 4; Rest 500; Check 'a click elsewhere closes it' (-not (IsOpen))
  $x = Get-Process -Id $p.Id; "after use: private $([math]::Round($x.PrivateMemorySize64/1MB,1)) MB, handles $($x.HandleCount)"
  Go ($f.Left + 200) ($f.Top + 100); Press 2 4; Rest 3500; $q = Rect (Bar); Isle 420; Press 8 16; Rest 300; [System.Windows.Forms.SendKeys]::SendWait('{UP}{ENTER}'); Check 'it quits' ($p.WaitForExit(4000))
  $s = Get-Content "$t\screen.txt"; Check 'the time of this window was counted' (@($s | Where-Object { $_ -match "^$today`t\d+`t.*powershell\.exe`t" }).Count -eq 1); Check 'and nothing got lost' (@($s).Count -ge 81)
} finally {
  if (-not $p.HasExited) { Stop-Process -Id $p.Id }
  [System.Windows.Forms.Cursor]::Position = $old; $f.Close()
}
"$script:bad failed"

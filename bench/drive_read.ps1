# Asks our own windows what a screen reader would ask, with .tools\read_client.exe. No screen reader is started.
param([string]$Exe, [string]$Dir, [string]$Part)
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

$work = Join-Path $env:TEMP 'bloody-smooth-drive-read'
if (Test-Path $work) { Remove-Item -LiteralPath $work -Recurse -Force }
[void](New-Item -ItemType Directory -Force "$work\home", "$work\in\Harbour"); $in = "$work\in"
$env:BLOODY_SMOOTH_HOME = "$work\home"; $env:BLOODY_SMOOTH_SILENT = '1'; $env:BLOODY_SMOOTH_TEST_ADMIN = "$work\admin.txt"; $env:BLOODY_SMOOTH_TEST_BIN = "$work\bin"; $env:BLOODY_SMOOTH_TEST_PID = "$PID"
"name=Ada$([char]10)theme=0$([char]10)alt_space=0" | Set-Content "$work\home\settings.txt" -Encoding ASCII
foreach ($n in 'Anchor', 'Buoy', 'Compass') { Set-Content "$in\$n.txt" "The $n" }; 1..60 | ForEach-Object { Set-Content ("$in\Wave {0:d2}.txt" -f $_) 'x' }
$client = Join-Path $PSScriptRoot '..\.tools\read_client.exe'; $script:title = 'Bloody Smooth bar'; $script:id = 0
[Console]::OutputEncoding = [Text.Encoding]::UTF8
function Ask { @(& $client $script:id $script:title @args) }
function Tree { $t = Ask tree; $script:last = $t; $t }
function Has($what, $pattern) { Check $what (@($script:last -match $pattern).Count -gt 0) }
function Do-It($how, $name, $more) { $r = if ($null -ne $more) { Ask $how $name $more } else { Ask $how $name }; Rest 450; if ("$r" -ne 'done') { Check "$how $name ($r)" $false } }
function Listen($seconds) { $i = New-Object Diagnostics.ProcessStartInfo $client, "$($script:id) ""$($script:title)"" listen $seconds"; $i.UseShellExecute = $false; $i.RedirectStandardOutput = $true; $i.StandardOutputEncoding = [Text.Encoding]::UTF8; $i.CreateNoWindow = $true
  $q = [Diagnostics.Process]::Start($i); [void]$q.StandardOutput.ReadLine(); $q }
function Heard($q) { $q.StandardOutput.ReadToEnd() -split "\r?\n" | Where-Object { $_ } }
function Twice { $n = @($script:last | Where-Object { $_ -match '^\s*\w+ ""' -and $_ -notmatch '^\s*(other|window|pane) ' }); $n | Select-Object -First 3 | ForEach-Object { Write-Host "  $_" }; $n.Count -eq 0 }
function Bar { Mine $p.Id $none 'Bloody Smooth bar' $true }
function Tap($v) { [U]::keybd_event($v, 0, 0, $zero); Rest 25; [U]::keybd_event($v, 0, 2, $zero); Rest 60 }
function Word($s) { foreach ($c in $s.ToUpper().ToCharArray()) { if ([U]::GetForegroundWindow() -ne $script:h) { Check 'our window has the keyboard' $false; return }; Tap ([byte]$c) }; Rest 250 }
function Key($v) { if ([U]::GetForegroundWindow() -ne $script:h) { Check 'our window has the keyboard' $false; return }; Tap $v; Rest 200 }
$f.Show(); $f.Activate(); Go ($f.Left + 100) ($f.Top + 60); Press 2 4
$p = $null
try {
  if ($Part -eq 'bar') {
    $p = Start-Process $Exe -PassThru; $script:id = $p.Id; [void](Until 4000 { (Bar) -ne $zero }); Rest 1500; $script:h = Bar
    $loaded = { $p.Refresh(); @($p.Modules | Where-Object { $_.ModuleName -eq 'uiautomationcore.dll' }).Count }
    "library loaded before anybody asks: $(& $loaded)"
    [void](Tree); Has 'memory has a value' 'button "Memory, \d+%'; Has 'Start is there' 'button "Start" folded'; Has 'the pill is there' 'button "Good '; Has 'quick settings are there' 'button "Quick settings, .*folded'
    Check 'apps are there' (@($last -match 'button "').Count -gt 8); Check 'nothing is without a name' (Twice)
    "bar: $($last.Count) things"; $last | Where-Object { $_ -match '"(Memory|Start|Good|Processor|Disk|Tray icons|Show desktop)' }
    $r = [regex]::Match(($last -match '"Start"')[0], '\[(-?\d+),(-?\d+),(-?\d+),(-?\d+)\]').Groups; $x = [int](([int]$r[1].Value + [int]$r[3].Value) / 2); $y = [int](([int]$r[2].Value + [int]$r[4].Value) / 2)
    Check 'the point says the same' ("$(Ask at $x $y)" -match 'button "Start"')
    $e = Listen 9; Do-It press 'Start'; [void](Tree); Has 'Start is open' 'button "Start" unfolded|group "Start"'; Has 'the field has the keyboard' 'edit "Search apps.*FOCUS'
    Word 'notep'; Rest 700; [void](Tree); Has 'a result has the keyboard' 'item ".*FOCUS'; Has 'its place is told' 'item ".* 1/\d+'; Has 'the field has its text' 'edit "Search apps.*value="notep"'
    Do-It set 'Search apps' 'calc'; [void](Tree); Has 'a text can be set' 'edit "Search apps.*value="calc"'; Key 0x1B; Key 0x1B
    $e = Heard $e; Check 'the field is told of' (@($e -match '^focus: edit "Search apps').Count -gt 0); Check 'and the result' (@($e -match '^focus: item "').Count -gt 0); "told: $($e.Count) lines"
    [void](Tree); if (@($last -match 'group "Start"').Count) { Key 0x1B }
    # The home panel.
    Do-It press 'Good '; [void](Tree); Has 'the home panel is open' 'group "Home panel"'; Has 'the timer has its length' 'text "Timer, \d+ minutes"'; Has 'today is chosen' 'radio ".*, today.*chosen'; Check 'nothing is without a name there' (Twice)
    Do-It set 'Add a plan' 'Dentist 13:00 tomorrow'; Key 0x0D; Do-It press 'To do'; [void](Tree); Has 'the tab is chosen' 'tab "To do" chosen'
    Do-It set 'Add something to do' 'Buy rope'; Key 0x0D; Do-It press 'Buy rope'; [void](Tree); Has 'a task is ticked off' 'check "Buy rope" on'; Has 'the plan is there' 'plan"|text "13:00 Dentist'
    Do-It press 'More time'; Key 0x1B
    # Quick settings. Nothing is switched here, only the volume of nobody and the pages.
    Do-It press 'Quick settings'; [void](Tree); Has 'Wi-Fi is a switch' 'check "Wi-Fi" (on|off)'; Has 'the volume is a slider' 'slider "Volume" at=\d+ value="\d+%"'; Check 'nothing is without a name there' (Twice)
    Do-It press 'Power modes'; [void](Tree); Has 'the page with the power modes' 'group "Power mode"'; Has 'one is chosen' 'radio ".*chosen'; Do-It press 'Back'; Key 0x1B
    # Settings.
    Do-It press 'Start'; [void](Tree); Has 'the gear in Start is that of Windows' 'button "Windows settings"'; Key 0x1B; Do-It press 'Good '; Do-It press 'Settings of the home panel'; [void](Tree)
    if (@($last -match 'group "Bloody Smooth settings"').Count -eq 0) { Check 'the settings are open' $false; $last | Where-Object { $_ -match 'group' } }
    foreach ($n in @($last -match '^\s*tab "' | ForEach-Object { [regex]::Match($_, '"(.*?)"').Groups[1].Value })) { Do-It choose $n; [void](Tree); Has "page $n" ('tab "' + [regex]::Escape($n) + '" chosen'); if (-not (Twice)) { Check "names on page $n" $false } }
    Do-It choose 'Appearance'; [void](Tree); "sliders: $(@($last -match 'slider "').Count), choices: $(@($last -match 'radio "').Count), away: $(@($last -match ' away').Count)"
    Do-It set 'Tint' 40; [void](Tree); Has 'a slider goes where it is told' 'slider "Tint.*at=(39|40|41) '
    $away = [regex]::Match("$(@($last -match '(check|slider) ".* away')[0])", '"(.*?)"').Groups[1].Value
    if ($away) { Do-It see $away; [void](Tree); Check 'what is out of sight can be brought in' (@($last | Where-Object { $_ -match [regex]::Escape($away) -and $_ -notmatch ' away' }).Count -gt 0) }
    $s = [IO.File]::ReadAllText("$work\home\settings.txt"); Check 'it is kept' ($s -match 'tint=(39|40|41)'); Do-It press '=Close'
    "library loaded afterwards: $(& $loaded)"; Check 'it still runs' (-not $p.HasExited)
  } elseif ($Part -eq 'more') {
    $t = "$work\home"; $env:BLOODY_SMOOTH_TEST_SKY = $t; $env:BLOODY_SMOOTH_TEST_WALL = "$t\now.txt"; $env:BLOODY_SMOOTH_TEST_WALLS = "$t\walls"; $env:BLOODY_SMOOTH_TEST_HUB = "$t\hub.html"; [void](New-Item -ItemType Directory "$t\walls")
  $n = Get-Date; $first = $n.Date; $hours = 0..167; $codes = 0, 1, 2, 3, 45, 61, 73, 95; $c = [Globalization.CultureInfo]::InvariantCulture
  $list = { param($make) ($hours | ForEach-Object $make) -join ',' }
  $time = & $list { '"' + $first.AddHours($_).ToString('yyyy-MM-ddTHH:mm') + '"' }
  $deg = & $list { (12 + 6 * [math]::Sin($_ / 24 * 6.283)).ToString('0.0', $c) }
  $code = & $list { $codes[[math]::Floor(($_ - $n.Hour + 240) / 2) % 8] }
  $wet = & $list { ($_ * 7) % 90 }; $day = & $list { [int](($_ % 24) -ge 6 -and ($_ % 24) -lt 18) }
  $dates = (0..6 | ForEach-Object { '"' + $first.AddDays($_).ToString('yyyy-MM-dd') + '"' }) -join ','
  "{`"current_units`":{`"time`":`"iso8601`"},`"current`":{`"time`":`"$($n.ToString('yyyy-MM-ddTHH:mm'))`",`"temperature_2m`":17.2,`"apparent_temperature`":-3.4,`"relative_humidity_2m`":62,`"wind_speed_10m`":14.4,`"weather_code`":2,`"is_day`":1},`"hourly`":{`"time`":[$time],`"temperature_2m`":[$deg],`"weather_code`":[$code],`"precipitation_probability`":[$wet],`"is_day`":[$day]},`"daily`":{`"time`":[$dates],`"weather_code`":[2,61,0,3,73,95,45],`"temperature_2m_max`":[15.1,17.0,19.4,15.0,17.2,9,9],`"temperature_2m_min`":[6.2,-7.0,8.1,9.0,10.4,1,1]}}" | Set-Content "$t\forecast.json" -Encoding ASCII
    for ($i = 0; $i -lt 14; $i++) {
      $b = New-Object System.Drawing.Bitmap 1600, 900; $g = [System.Drawing.Graphics]::FromImage($b)
      $c = { param($n) [System.Drawing.Color]::FromArgb((60 + $n * 47) % 256, (120 + $n * 83) % 256, (200 + $n * 29) % 256) }
      $g.FillRectangle((New-Object System.Drawing.Drawing2D.LinearGradientBrush (New-Object System.Drawing.Rectangle 0, 0, 1600, 900), (& $c $i), (& $c ($i + 3)), 45), 0, 0, 1600, 900); $g.FillEllipse([System.Drawing.Brushes]::White, 700, 350, 200, 200)
      $b.Save("$t\walls\sample$('{0:00}' -f $i).jpg", [System.Drawing.Imaging.ImageFormat]::Jpeg); $b.Dispose()
    }
    "$t\walls\sample00.jpg" | Set-Content $env:BLOODY_SMOOTH_TEST_WALL -Encoding ASCII -NoNewline
    $cells = ''; for ($i = 370; $i -ge 0; $i--) { $d = (Get-Date).AddDays(-$i); $n = if ($i -le 4) { 5 - $i } elseif ($i % 5 -eq 0) { $i % 13 } else { 0 }; $l = [math]::Min(4, [math]::Ceiling($n / 3)); $cells += "<td tabindex=""0"" data-date=""$($d.ToString('yyyy-MM-dd'))"" id=""day-$i"" data-level=""$l"" class=""ContributionCalendar-day""></td><tool-tip id=""tip-$i"" for=""day-$i"" class=""x"">$(if ($n) { "$n contributions" } else { 'No contributions' }) on some day.</tool-tip>`n" }
    "<html>$cells</html>" | Set-Content "$t\hub.html" -Encoding ASCII
    $today = [int]([math]::Floor(((Get-Date).Date - [datetime]'1970-01-01').TotalDays))
    $lines = foreach ($d in 9..0) { $rank = 0; foreach ($a in @('explorer', 'File Explorer', 5400), @('C:\Windows\System32\notepad.exe', 'Harbour notes', 4100), @('C:\Windows\System32\mspaint.exe', 'Tide charts', 2500), @('C:\Windows\System32\cmd.exe', 'Log book', 900), @('C:\Windows\regedit.exe', 'Cargo list', 600), @('C:\Windows\hh.exe', 'Handbook', 300), @('C:\Windows\System32\msinfo32.exe', 'Ship state', 120), @('C:\Windows\System32\charmap.exe', 'Signals', 45)) { $rank++; "$($today - $d)`t$([int]($a[2] * (1 + ($d * $rank) % 4) / 2))`t$($a[0])`t$($a[1])" } }
    ($lines -join "$([char]10)") + "$([char]10)" | Set-Content "$t\screen.txt" -Encoding ASCII
    "name=Ada$([char]10)theme=0$([char]10)tray=0$([char]10)disk=0$([char]10)memory=0$([char]10)processor=0$([char]10)screen_time=1$([char]10)github=1$([char]10)wallpaper=1$([char]10)github_name=ada-l$([char]10)town=Tidewater$([char]9)North Coast$([char]9)10.12,-20.50" | Set-Content "$t\settings.txt" -Encoding ASCII
    $reg = 'Software\BloodySmoothTest'; $env:BLOODY_SMOOTH_TEST_USES = $reg; $root = [Microsoft.Win32.Registry]::CurrentUser
    function Use($on) { $r = $root.CreateSubKey("$reg\microphone\NonPackaged\$((Get-Process -Id $PID).Path -replace '\\', '#')"); $r.SetValue('LastUsedTimeStart', [DateTime]::UtcNow.ToFileTimeUtc(), 'QWord'); $r.SetValue('LastUsedTimeStop', $(if ($on) { [long]0 } else { [DateTime]::UtcNow.ToFileTimeUtc() }), 'QWord'); $r.Close() }
    Use $false
    $p = Start-Process $Exe -PassThru; $script:id = $p.Id; [void](Until 4000 { (Bar) -ne $zero }); Rest 4000; $script:h = Bar
    [void](Tree); Has 'the weather is told' 'button "Weather, -?\d+.*folded'; Has 'GitHub is told' 'button "GitHub, 5 contributions today" folded'; Has 'screen time is told' 'button "Screen time, \d+h'
    Do-It press 'Weather'; [void](Tree); Has 'the forecast' 'text "Tidewater, '; Has 'its days' 'text "Today, .* to '; Check 'nothing is without a name' (Twice); Key 0x1B
    Do-It press 'GitHub'; [void](Tree); Has 'the days in a row' 'text "\d+ days in a row"'; $last | Where-Object { $_ -match '^\s*text' }; Has 'the profile' 'button "Open profile"'; Key 0x1B
    Do-It press 'Screen time'; [void](Tree); Has 'the apps of today' 'text "File Explorer, '; $last | Where-Object { $_ -match '^\s*text' } | Select-Object -First 3; Has 'the day has the keyboard' 'radio "Today, .*chosen FOCUS'; Do-It press 'Day before'; [void](Tree); Has 'the day before' 'radio "Yesterday, .*chosen FOCUS'; Key 0x1B
    Do-It press 'Wallpaper'; [void](Tree); Has 'the pictures' 'item "sample00.jpg" chosen.* 1/14'; Has 'some are out of sight' 'item "sample13.jpg".* away'
    Do-It see 'sample13'; [void](Tree); Check 'one can be brought into sight' (@($last | Where-Object { $_ -match 'sample13' -and $_ -notmatch ' away' }).Count -eq 1)
    Do-It press 'sample02'; Check 'and put up' ((Get-Content $env:BLOODY_SMOOTH_TEST_WALL -Raw) -like '*sample02.jpg'); Key 0x1B; [void](Tree); if (@($last -match 'group "Wallpaper"').Count) { Do-It press 'Wallpaper' }
    # What the pill says goes to the screen reader by itself.
    $e = Listen 5; Rest 500; Use $true; $r = Heard $e; Check 'news in the pill are read out' (@($r -match '^news: .*microphone').Count -gt 0); $r | Where-Object { $_ -match '^news' }; Use $false; Rest 1500
    # The titles of real windows are only counted.
    foreach ($v in 0x11, 0x12, 0x09) { [U]::keybd_event($v, 0, 0, $zero) }; foreach ($v in 0x09, 0x12, 0x11) { [U]::keybd_event($v, 0, 2, $zero) }; Rest 900
    [void](Tree); Has 'the switcher is told' 'group "Windows"'; Check 'one window has the keyboard' (@($last -match '^\s*item .*FOCUS').Count -eq 1); Check 'nothing is without a name there' (Twice); Key 0x1B; Rest 300
    [U]::keybd_event(0x12, 0, 0, $zero); Tap 0x20; [U]::keybd_event(0x12, 0, 2, $zero); Rest 500; [void](Tree); Has 'quick search is told' 'edit "Search" value="" FOCUS'
    Word 'calc'; Rest 700; [void](Tree); Has 'its best answer has the keyboard' 'item ".* 1/\d+ FOCUS'; Key 0x1B; Key 0x1B; Rest 300
    [U]::keybd_event(0x5B, 0, 0, $zero); Tap 0x56; [U]::keybd_event(0x5B, 0, 2, $zero); Rest 600; [void](Tree); Has 'the clipboard list is told' 'edit "Search what you copied"'; Has 'its tabs' 'tab "All" chosen'; Key 0x1B
    Check 'it still runs' (-not $p.HasExited)
  } elseif ($Part -eq 'folder') {
    $script:title = '*'; $p = Start-Process $Exe "--files ""$in""" -PassThru; $script:id = $p.Id
    [void](Until 4000 { $script:h = $p.MainWindowHandle; $p.Refresh(); $h -ne $zero }); [void][U]::SetWindowPos($h, [IntPtr](-1), 0, 0, 0, 0, 3); Rest 900
    [void](Tree); "folder: $($last.Count) things"; Has 'the list has its name' 'list "in"'; Has 'a file is told with its date and size' 'item "Anchor.txt, .*KB.*\d+/64'; Has 'tools' 'button "Paste|button "New"'; Has 'columns' 'header "Name, sorted'; Check 'nothing is without a name' (Twice)
    Check 'the window is in front' (Until 1500 { [U]::GetForegroundWindow() -eq $h })
    $e = Listen 7; Key 0x28; Key 0x28; [void](Tree); Has 'the entry has the keyboard' 'item ".* chosen .*FOCUS'; $here = "$(Ask focus)"; Check 'Windows says the same' ($here -match '^item "')
    Key 0x23; [void](Tree); Has 'the last one too' 'item "Wave 60.*FOCUS'; Key 0x24
    Do-It choose 'Buoy'; [void](Tree); $e = Heard $e; Check 'each step is told' (@($e -match '^focus: item "').Count -ge 3); $e | Select-Object -First 4
    Do-It press 'Details pane'; [void](Tree); Has 'the details pane is a switch' 'check "Details pane" on'
    Key 0x24; Do-It press 'Harbour'; [void](Tree); Has 'a folder opens' 'list "Harbour, '; Has 'back can be used' 'button "Back" \['
    Do-It press 'Back'; [void](Tree); Has 'and back' 'list "in"'
    Do-It choose 'Buoy'; Key 0x20; [void](Tree); Has 'the look into a file is told' 'group "Buoy.txt'; Has 'with its text' 'text "The Buoy"'; Do-It press '=Close'
    # Many files at once.
    Key 0x24; [U]::keybd_event(0x11, 0, 0, $zero); Tap 0x41; [U]::keybd_event(0x11, 0, 2, $zero); Rest 200; Key 0x71; [void](Tree); Has 'the names of many are told' 'text "Anchor.txt becomes Anchor.txt"'; Has 'the button cannot be used yet' 'button "Rename" disabled'
    $t = "$(Ask focus)"; Check 'the pattern has a name' ($t -match 'edit "New name\.'); Do-It set '=Replace' 'Wave'; Do-It press '=Cancel'
    Do-It press 'Address, '; $t = "$(Ask focus)"; Check 'the field of Windows has a name' ($t -match 'edit "Address"'); $t; Key 0x1B
    Check 'it still runs' (-not $p.HasExited)
  } else {
    $script:title = 'Task Manager'; $p = Start-Process $Exe '--tasks' -PassThru; $script:id = $p.Id
    [void](Until 4000 { $p.Refresh(); $script:h = $p.MainWindowHandle; $h -ne $zero }); [void][U]::SetWindowPos($h, [IntPtr](-1), 0, 0, 0, 0, 3); Rest 2500
    [void](Tree); "tasks: $($last.Count) things"; Has 'eight pages' 'tab "Rules".* 8/8'; Has 'columns with their sums' 'header "CPU, \d+%'; Has 'lines with their values' 'item ".*, CPU .*Memory .*folded'; Check 'nothing is without a name' (Twice)
    foreach ($n in 'Performance', 'App history', 'Startup apps', 'Users', 'Details', 'Services', 'Rules') { Do-It choose $n; Rest 500; [void](Tree); Has "page $n" ('tab "' + $n + '" chosen'); if (-not (Twice)) { Check "names on page $n" $false } }
    Do-It choose 'Performance'; [void](Tree); Has 'a meter has its value' 'radio "CPU, .*%.*chosen .*FOCUS'; Do-It choose 'Memory'; [void](Tree); Has 'another one can be chosen' 'radio "Memory.*chosen'
    Do-It choose 'Processes'; Key 0x28; Key 0x28; [void](Tree); Has 'the marked line has the keyboard' 'item ".*FOCUS'
    Check 'it still runs' (-not $p.HasExited)
  }
} finally {
  if ($p -and -not $p.HasExited) { Stop-Process -Id $p.Id }
  if ($reg) { [Microsoft.Win32.Registry]::CurrentUser.DeleteSubKeyTree($reg, $false) }
  Rest 300; if (Test-Path $work) { Remove-Item -LiteralPath $work -Recurse -Force }
  [System.Windows.Forms.Cursor]::Position = $old; $f.Close()
}
"$script:bad failed"

# Drives what came with 0.19. -Part uses, shot, desk, peek, steam, cal, or real for the menu on the real desktop, which goes back to the windows at the end.
param([string]$Exe, [string]$Dir, [int]$Apps = 4, [ValidateSet('uses', 'shot', 'desk', 'peek', 'steam', 'cal', 'real')][string]$Part = 'uses')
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
$env:BLOODY_SMOOTH_HOME = Join-Path $env:TEMP "bloody-smooth-drive-small-$Part"
if (Test-Path $env:BLOODY_SMOOTH_HOME) { Remove-Item $env:BLOODY_SMOOTH_HOME -Recurse }
[void](New-Item -ItemType Directory $env:BLOODY_SMOOTH_HOME); "name=Ada`ntheme=0`nalt_space=0`ndesktop_menu=$([int]($Part -in 'desk', 'real'))" | Set-Content "$env:BLOODY_SMOOTH_HOME\settings.txt" -Encoding ASCII
function Bar { Mine $p.Id $none 'Bloody Smooth bar' $true }
function IsOpen { $q = Rect (Bar); ($q.B - $q.T) -gt 200 * $k }
function Keys($s) { if ([U]::GetForegroundWindow() -ne (Bar)) { Check "the panel has the keyboard before '$s'" $false; return }; [System.Windows.Forms.SendKeys]::SendWait($s); Rest 200 }
function Chord($a, $b) { [U]::keybd_event($a, 0, 0, $zero); Rest 30; [U]::keybd_event($b, 0, 0, $zero); Rest 30; [U]::keybd_event($b, 0, 2, $zero); Rest 30; [U]::keybd_event($a, 0, 2, $zero); Rest 350 }
function WinV { Chord 0x5B 0x56 }
# The pill is clicked, as Win+N belongs to the bar that runs here already.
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
$own = Join-Path $env:BLOODY_SMOOTH_HOME 'sample'; [void](New-Item -ItemType Directory $own)
$C = [System.Windows.Forms.Clipboard]; $clip = $null
# The middle of the pill, and of the app that is the last one in the row.
function Pill { $q = Rect (Bar); $q.L + ($q.Rt - $q.L) * 0.68 }
function LastApp { $q = Rect (Bar); $q.Rt - 46 * $k }
function Menu { Mine $p.Id '#32768' $none $true }
$reg = 'Software\BloodySmoothTest'
if ($Part -eq 'uses') {
  $env:BLOODY_SMOOTH_TEST_USES = $reg; $H = [Microsoft.Win32.Registry]::CurrentUser
  function Use($kind, $path, $on) { $r = $H.CreateSubKey("$reg\$kind\NonPackaged\$($path -replace '\\', '#')"); $r.SetValue('LastUsedTimeStart', [DateTime]::UtcNow.ToFileTimeUtc(), 'QWord'); $r.SetValue('LastUsedTimeStop', $(if ($on) { [long]0 } else { [DateTime]::UtcNow.ToFileTimeUtc() }), 'QWord'); $r.Close() }
  $me = (Get-Process -Id $PID).Path; Use 'microphone' $me $false; Use 'microphone' 'C:\gone\gone.exe' $true
}
if ($Part -eq 'shot') { $env:BLOODY_SMOOTH_TEST_SHOT = '1' }
if ($Part -eq 'desk') { $env:BLOODY_SMOOTH_TEST_DESK = 'Pretend desktop'; $env:BLOODY_SMOOTH_TEST_DESK_DIR = $own }
if ($Part -eq 'steam') {
  $env:BLOODY_SMOOTH_TEST_STEAM = "$own\steam"; $lib = "$own\second"
  foreach ($d in "$own\steam\steamapps", "$lib\steamapps", "$own\steam\appcache\librarycache\1234567") { [void](New-Item -ItemType Directory -Force $d) }
  function Game($dir, $id, $name, $state) { "`"AppState`"`n{`n`t`"appid`"`t`t`"$id`"`n`t`"name`"`t`t`"$name`"`n`t`"StateFlags`"`t`t`"$state`"`n}" | Set-Content "$dir\steamapps\appmanifest_$id.acf" -Encoding ASCII }
  "`"libraryfolders`"`n{`n`t`"0`"`n`t{`n`t`t`"path`"`t`t`"$("$own\steam" -replace '\\', '\\')`"`n`t}`n`t`"1`"`n`t{`n`t`t`"path`"`t`t`"$($lib -replace '\\', '\\')`"`n`t}`n}" | Set-Content "$own\steam\steamapps\libraryfolders.vdf" -Encoding ASCII
  Game "$own\steam" 1234567 'Zebrafish Racer' 4; Game $lib 7654321 'Zebrafish Harbour' 6; Game $lib 1111111 'Zebrafish Unfinished' 1026; Game "$own\steam" 228980 'Zebrafish Common Redistributables' 4
  $b = New-Object System.Drawing.Bitmap 32, 32; $g = [System.Drawing.Graphics]::FromImage($b); $g.Clear([System.Drawing.Color]::Lime); $b.Save("$own\steam\appcache\librarycache\1234567\0123456789abcdef0123456789abcdef01234567.jpg", [System.Drawing.Imaging.ImageFormat]::Jpeg)
}
if ($Part -eq 'cal') {
  $env:BLOODY_SMOOTH_TEST_CAL = "$own\a.ics"; $d0 = (Get-Date).ToString('yyyyMMdd')
  "BEGIN:VCALENDAR`r`nX-WR-CALNAME:Harbour club`r`nBEGIN:VEVENT`r`nUID:1`r`nSUMMARY:Boat check`r`nDTSTART;VALUE=DATE:$d0`r`nRRULE:FREQ=DAILY;INTERVAL=2`r`nEND:VEVENT`r`nBEGIN:VEVENT`r`nUID:2`r`nSUMMARY:Dinner at the pier`r`nDTSTART:${d0}T233000`r`nEND:VEVENT`r`nEND:VCALENDAR" | Set-Content "$own\a.ics" -Encoding ASCII
}
if ($Part -eq 'real') {
  Add-Type 'using System; using System.Text; using System.Runtime.InteropServices; public class N { [DllImport("user32", CharSet = CharSet.Unicode)] public static extern int GetClassName(IntPtr h, StringBuilder s, int n); }'
  function Under { $s = New-Object System.Text.StringBuilder 100; [void][N]::GetClassName([U]::WindowFromPoint((New-Object System.Drawing.Point $mx, $my)), $s, 100); "$s" }
  $env:BLOODY_SMOOTH_TEST_DESK_DIR = $own; $mx = $wa.Left + [int]($wa.Width / 2); $my = $wa.Top + [int]($wa.Height * 0.4); $p = Start-Process $Exe -PassThru
  try {
    [void](Until 4000 { (Bar) -ne $zero }); Rest 1000; Chord 0x5B 0x44; Rest 900; "under the pointer: $(Under)"
    if ((Under) -in 'SHELLDLL_DefView', 'SysListView32', 'WorkerW', 'Progman') {
      Go $mx $my; Press 8 16; Check 'the menu opens on the real desktop' (Until 2000 { (Menu) -ne $zero }); Rest 300
      [System.Windows.Forms.SendKeys]::SendWait('{DOWN 7}{ENTER}'); Check 'and has the keyboard' (Until 3000 { @(Get-ChildItem $own -Directory).Count -eq 1 }); Rest 200; Check 'and is closed' ((Menu) -eq $zero)
    } else { Check 'the desktop is there' $false }
    Chord 0x5B 0x44; Rest 500
  } finally { if (-not $p.HasExited) { Stop-Process -Id $p.Id }; [System.Windows.Forms.Cursor]::Position = $old }
  "$script:bad failed"; exit
}
$f.Show(); $f.Activate(); Go ($f.Left + 100) ($f.Top + 400); Press 2 4
if (-not (Test-Path $Exe)) { "FAIL  $Exe is not there"; if ($f) { $f.Close() }; exit 1 }
$p = Start-Process $Exe -PassThru
try {
  [void](Until 4000 { There }); Rest 1000; $q = Rect (Bar); $y = ($q.T + $q.B) / 2; $w0 = Wide
  if ($Part -eq 'uses') {
    Shot 'uses-0'; Use 'microphone' $me $true; Check 'the pill gets wider' (Until 4000 { (Wide) -gt $w0 + 10 }); Shot 'uses-1-begins'; Rest 9000; Shot 'uses-2-sign'; Check 'a sign stays' ((Wide) -gt $w0 + 10); $w1 = Wide
    Use 'webcam' $me $true; Rest 3000; Shot 'uses-3-both'; Rest 7000; Check 'two signs are wider' ((Wide) -gt $w1 + 10); Shot 'uses-4-signs'
    Use 'webcam' $me $false; Use 'microphone' $me $false; Check 'without them the bar is as before' (Until 4000 { [math]::Abs((Wide) - $w0) -le 2 }); Shot 'uses-5-after'
    Use 'microphone' $me $true; Rest 3000; Settings; $script:page = 5; Page 5; Shot 'uses-6-settings'; Row 6; Check 'switched off' (Has 'microphone_camera=0'); Keys '{ESC}'; Check 'the sign is gone' (Until 4000 { [math]::Abs((Wide) - $w0) -le 2 })
  } elseif ($Part -eq 'shot') {
    $had = $C::GetText(); $kind = if ($had) { 'text' } elseif ($C::ContainsFileDropList()) { 'files' } elseif ($C::ContainsImage()) { 'image' } else { '' }
    if ($kind -eq 'files') { $had = $C::GetFileDropList() } elseif ($kind -eq 'image') { $had = $C::GetImage() }; $clip = $kind
    $f.AllowDrop = $true; $script:got = @(); $f.add_DragEnter({ param($s, $e) $e.Effect = 'Copy' }); $f.add_DragDrop({ param($s, $e) $script:got = @($e.Data.GetData('FileDrop')) })
    $b = New-Object System.Drawing.Bitmap 640, 360; $g = [System.Drawing.Graphics]::FromImage($b); $g.Clear([System.Drawing.Color]::DarkOrange); $g.FillEllipse([System.Drawing.Brushes]::White, 220, 80, 200, 200)
    function Copy-Picture { $d = New-Object System.Windows.Forms.DataObject; $d.SetImage($b); $C::SetDataObject($d, $true); Rest 900 }
    Copy-Picture; Shot 'shot-1-waits'
    $x = Pill; Go $x $y; Rest 400; Shot 'shot-2-pointed'; [U]::mouse_event(2, 0, 0, 0, $zero); Rest 60
    for ($i = 1; $i -le 14; $i++) { [void][U]::SetCursorPos([int]$x, [int]($y - 25 * $i * $k)); [U]::mouse_event(1, 0, 0, 0, $zero); Rest 30 }
    Rest 200; [U]::mouse_event(4, 0, 0, 0, $zero); Rest 700; Check 'dragged out it is a file' ($script:got.Count -eq 1 -and $script:got[0] -like '*.png' -and (Test-Path $script:got[0])); Shot 'shot-3-after'
    $o = (Get-Content "$env:BLOODY_SMOOTH_HOME\settings.txt") -match '^islands='; Check 'no island moved' (-not $o -or $o -match 'islands=disk memory processor tray status pill')
    # Without the pointer on it it goes by itself; with the pointer it stays.
    Go ($f.Left + 100) ($f.Top + 400); Copy-Picture; $w1 = Wide; Rest 12000; Shot 'shot-4-gone'; "wide $w0, with a picture $w1, later $(Wide)"
    Copy-Picture; Go (Pill) $y; Rest 13000; Shot 'shot-5-stays'; Check 'it stays under the pointer' ((Wide) -eq $w1)
    Go ($f.Left + 100) ($f.Top + 400); Settings; $script:page = 5; Page 5; Row 5; Check 'switched off' (Has 'screenshots=0'); Keys '{ESC}'; Rest 300; $w2 = Wide; Copy-Picture; Check 'then nothing waits' ((Wide) -eq $w2)
  } elseif ($Part -eq 'desk') {
    $f.TopMost = $false
    $w = New-Object System.Windows.Forms.Form; $w.Text = 'Pretend desktop'; $w.FormBorderStyle = 'None'; $w.StartPosition = 'Manual'; $w.Bounds = New-Object System.Drawing.Rectangle ($wa.Left + 200), ($wa.Top + 60), 1000, 700; $w.BackColor = 'DarkSlateGray'
    $box = New-Object System.Windows.Forms.ListBox; $box.Bounds = New-Object System.Drawing.Rectangle 20, 20, 200, 200; [void]$box.Items.AddRange(@('one', 'two', 'three')); $w.Controls.Add($box)
    $script:rights = 0; $w.add_MouseUp({ param($s, $e) if ($e.Button -eq 'Right') { $script:rights++ } }); $script:on = 0; $box.add_MouseUp({ param($s, $e) if ($e.Button -eq 'Right') { $script:on++ } })
    $w.Show(); $w.Activate(); Rest 400; $mx = $w.Left + 500; $my = $w.Top + 250
    function Open-Menu { Go $mx $my; Press 8 16; $ok = Until 1500 { (Menu) -ne $zero }; Rest 250; $ok }
    Check 'a right click opens the menu' (Open-Menu); $r = Rect (Menu); Check 'at the pointer' ([math]::Abs($r.L - $mx) -lt 12 -and [math]::Abs($r.T - $my) -lt 12); Shot 'desk-1-menu'
    [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Rest 300; Check 'Escape closes it' ((Menu) -eq $zero); Check 'the desktop did not see the click' ($script:rights -eq 0)
    [void](Open-Menu); [System.Windows.Forms.SendKeys]::SendWait('{DOWN 7}{ENTER}'); Check 'New folder makes one' (Until 3000 { @(Get-ChildItem $own -Directory).Count -eq 1 })
    [void](Open-Menu); [System.Windows.Forms.SendKeys]::SendWait('{DOWN 8}{ENTER}'); Check 'New text document makes one' (Until 3000 { @(Get-ChildItem $own -File).Count -eq 1 })
    [void](Open-Menu); [System.Windows.Forms.SendKeys]::SendWait('{UP}{ENTER}'); Check 'the menu of Windows gets the click' (Until 2000 { $script:rights -eq 1 }); Rest 200
    Go ($w.Left + 60) ($w.Top + 32); Press 8 16; Check 'on an icon the click goes on' (Until 2000 { $script:on -eq 1 }); Rest 300; Check 'without our menu' ((Menu) -eq $zero)
    Go $mx $my; [U]::keybd_event(0x10, 0, 0, $zero); Rest 40; Press 8 16; [U]::keybd_event(0x10, 0, 2, $zero); Rest 300; Check 'with Shift, too' ($script:rights -eq 2 -and (Menu) -eq $zero)
    Go ($w.Left - 80) $my; Press 8 16; Rest 500; Check 'elsewhere nothing happens' ((Menu) -eq $zero); $w.Activate(); Rest 300
    Check 'the menu again' (Open-Menu); [System.Windows.Forms.SendKeys]::SendWait('{UP 2}'); Rest 300; Shot 'desk-1b-menu'; [System.Windows.Forms.SendKeys]::SendWait('{ENTER}'); Rest 700; Shot 'desk-1c-after'; Check 'the settings open' (IsOpen); $script:page = 0; Row 9; Check 'switched off' (Has 'desktop_menu=0'); Shot 'desk-2-settings'; Keys '{ESC}'; Rest 300
    $w.Activate(); Go $mx $my; Press 8 16; Rest 500; Check 'then the click is not ours' ($script:rights -eq 3 -and (Menu) -eq $zero); $w.Close()
  } elseif ($Part -eq 'peek') {
    $w = New-Object System.Windows.Forms.Form; $f.TopMost = $false; $w.Text = 'Harbour plan'; $w.StartPosition = 'Manual'; $w.BackColor = 'SteelBlue'; $w.Bounds = New-Object System.Drawing.Rectangle ($wa.Left + 80), ($wa.Top + 80), 700, 400; $w.Show(); Rest 1200
    # Takes the window by its preview and drags it to a place, without letting go.
    function Carry($tx, $ty) {
      Go ($f.Left + 40) ($f.Top + 700); Rest 500; Go (LastApp) $y; $h = Peek; if ($h -eq $zero) { return $false }; $r = Rect $h; $x0 = ($r.L + $r.Rt) / 2; $y0 = $r.T + ($r.B - $r.T) * 0.6; Go $x0 $y0; Rest 200; Shot 'peek-0'
      [U]::mouse_event(2, 0, 0, 0, $zero); Rest 60
      for ($i = 1; $i -le 15; $i++) { [void][U]::SetCursorPos([int]($x0 + ($tx - $x0) * $i / 15), [int]($y0 + ($ty - $y0) * $i / 15)); [U]::mouse_event(1, 0, 0, 0, $zero); Rest 25 }
      Rest 200; $true
    }
    function Drop { [U]::mouse_event(4, 0, 0, 0, $zero); Rest 500 }
    function Near($r, $tx, $ty) { [math]::Abs(($r.L + $r.Rt) / 2 - $tx) -lt 20 * $k -and [math]::Abs($r.T + 16 * $k - $ty) -lt 14 * $k }
    $tx = $wa.Left + 1000; $ty = $wa.Top + 300
    Check 'the preview can be taken' (Carry $tx $ty); Shot 'peek-1-carried'; Check 'the window is under the pointer' (Near (Rect $w.Handle) $tx $ty); Drop; $r = Rect $w.Handle; Check 'and stays there' (Near $r $tx $ty); Check 'as big as before' ($r.Rt - $r.L -eq 700); Check 'the previews are gone' (Until 1500 { (Mine $p.Id 'BloodySmoothPeek' $none $true) -eq $zero }); Shot 'peek-2-put'
    $was = Rect $w.Handle; [void](Carry ($wa.Left + 500) ($wa.Top + 500)); Check 'it follows again' (Near (Rect $w.Handle) ($wa.Left + 500) ($wa.Top + 500)); [U]::keybd_event(0x1B, 0, 0, $zero); Rest 50; [U]::keybd_event(0x1B, 0, 2, $zero); Rest 400; $r = Rect $w.Handle; Check 'Escape puts it back' ($r.L -eq $was.L -and $r.T -eq $was.T); Drop
    $w.WindowState = 'Maximized'; Rest 500; [void](Carry $tx $ty); Check 'a maximised window gets its own size' ((Rect $w.Handle).Rt - (Rect $w.Handle).L -eq 700); Drop; Check 'and keeps it on the same screen' ($w.WindowState -eq 'Normal')
    [void](Carry $tx ($wa.Top)); Drop; Check 'at the top edge it fills the screen' (Until 1500 { $w.WindowState -eq 'Maximized' }); $w.WindowState = 'Normal'; Rest 300
    $w.WindowState = 'Minimized'; Rest 600; [void](Carry $tx $ty); Drop; Check 'a minimised one comes back there' ($w.WindowState -eq 'Normal' -and (Near (Rect $w.Handle) $tx $ty))
    $f.Activate(); Rest 300; Go ($f.Left + 40) ($f.Top + 700); Rest 500; Go (LastApp) $y; $r = Rect (Peek); Go (($r.L + $r.Rt) / 2) ($r.T + ($r.B - $r.T) * 0.6); Press 2 4; Check 'a click still brings it to the front' (Until 1500 { [U]::GetForegroundWindow() -eq $w.Handle }); $w.Close()
  } elseif ($Part -eq 'steam') {
    Chord 0x5B 0x53; Check 'the search opens' (IsOpen); Keys 'zebrafish'; Rest 900; Shot 'steam-1-search'; Keys '{ESC}'; Keys '{ESC}'; Rest 300
    Go ((Rect (Bar)).Rt - (25 + 42 * $Apps) * $k) $y; Press 2 4; Rest 600; Keys 'zebrafish'; Rest 900; Shot 'steam-2-start'; Keys '{ESC}'; Keys '{ESC}'
  } else {
    $had = $C::GetText(); if ($had) { $clip = 'text' }
    Settings; $script:page = 3; Page 3; Row 13 700; Keys 'nonsense{ENTER}'; Shot 'cal-1-nonsense'; Check 'nonsense is not taken' (-not (Has 'calendar_address=nonsense')); Keys '^{BACKSPACE}'
    if ($clip -or -not $C::GetDataObject().GetFormats().Count) { $C::SetText('https://calendar.example.com/private/abc.ics'); Rest 200; Keys '^v' } else { Keys 'https://calendar.example.com/private/abc.ics' }
    Shot 'cal-2-typed'; Keys '{ENTER}'; Check 'the address is kept' (Has 'calendar_address=calendar.example.com/private/abc.ics'); Rest 900; Shot 'cal-3-added'; Keys '{ESC}'; Rest 300
    $q = Rect (Bar); Go ($q.Rt - [int]((120 + 42 * $Apps) * $k)) ($q.B - [int](23 * $k)); Press 2 4; [void](Until 1500 { IsOpen }); Rest 600; Shot 'cal-4-home'; Keys '{ESC}'; Rest 300; Check 'its plans are not kept in our file' (-not (Test-Path "$env:BLOODY_SMOOTH_HOME\home.txt") -or -not (Select-String 'Dinner' "$env:BLOODY_SMOOTH_HOME\home.txt"))
    Settings; Page 3; $pages[3] = 'HSSMSSSHSHSMHMM'; Row 14 800; Check 'removed' (Until 1500 { -not (Select-String 'calendar_address' "$env:BLOODY_SMOOTH_HOME\settings.txt") }); Shot 'cal-5-removed'; Keys '{ESC}'; Rest 300; $q = Rect (Bar); Go ($q.Rt - [int]((120 + 42 * $Apps) * $k)) ($q.B - [int](23 * $k)); Press 2 4; [void](Until 1500 { IsOpen }); Rest 600; Shot 'cal-6-home'; Keys '{ESC}'
  }
  if (-not $p.HasExited) { $x = Get-Process -Id $p.Id; "after use: private $([math]::Round($x.PrivateMemorySize64/1MB,1)) MB, handles $($x.HandleCount)" } else { Check 'still runs' $false }
} finally {
  if (-not $p.HasExited) { Stop-Process -Id $p.Id }
  Files | Stop-Process
  if ($Part -eq 'uses') { $H.DeleteSubKeyTree($reg, $false) }
  if ($Part -eq 'shot') { if ($clip -eq 'text') { $C::SetText($had) } elseif ($clip -eq 'files') { $C::SetFileDropList($had) } elseif ($clip -eq 'image') { $C::SetImage($had) } else { $C::Clear() } }
  if ($Part -eq 'cal' -and $clip) { $C::SetText($had) }
  [System.Windows.Forms.Cursor]::Position = $old; $f.Close()
}
"$script:bad failed"

# Uses the settings with real clicks and keys, with a settings folder of its own.
param([string]$Exe, [string]$Dir, [int]$Apps, [string]$Part = "look")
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
# Stops when somebody moves the mouse while the test runs.
$script:last = $null
function Mine-Still { $c = [System.Windows.Forms.Cursor]::Position; if ($script:last -and ([math]::Abs($c.X - $last.X) -gt 6 -or [math]::Abs($c.Y - $last.Y) -gt 6)) { throw 'somebody uses the mouse, stopped' } }
function Go($x, $y) { Mine-Still; [void][U]::SetCursorPos($x, $y); [U]::mouse_event(1, 1, 0, 0, $zero); Rest 60; $script:last = [System.Windows.Forms.Cursor]::Position }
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
$env:BLOODY_SMOOTH_HOME = Join-Path $env:TEMP "bloody-smooth-drive-settings-$Part"
if (Test-Path $env:BLOODY_SMOOTH_HOME) { Remove-Item $env:BLOODY_SMOOTH_HOME -Recurse }
[void](New-Item -ItemType Directory $env:BLOODY_SMOOTH_HOME); "name=Ada`ntheme=$([int]($Part -eq 'act') + 0)" | Set-Content "$env:BLOODY_SMOOTH_HOME\settings.txt" -Encoding ASCII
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
# The folders part uses a place of its own in the registry, never the entries of Windows, and only writes down what would be opened.
$classes = 'Software\Bloody Smooth Test Classes'
function Entries { $t = "$env:BLOODY_SMOOTH_HOME\entries.reg"; reg export "HKCU\$classes" $t /y | Out-Null; $s = [IO.File]::ReadAllText($t); [IO.File]::Delete($t); $s }
function Opens($kind) { (Get-Item "HKCU:\$classes\$kind\shell\open\command" -ErrorAction SilentlyContinue | ForEach-Object { $_.GetValue('') }) }
function Taken { (Opens 'Directory') -eq "`"$Exe`" --files `"%1`"" -and (Opens 'Drive') -eq "`"$Exe`" --files `"%1`"" }
function Start-Again { $script:p = Start-Process $Exe -PassThru; [void](Until 4000 { (Bar) -ne $zero }); Rest 1000 }
if ($Part -eq 'folders') {
  Add-Type 'using System; using System.Runtime.InteropServices; public class W { [DllImport("user32")] public static extern bool SetForegroundWindow(IntPtr h); [DllImport("user32")] public static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l); [DllImport("user32")] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, IntPtr l); }'
  if (Test-Path "HKCU:\$classes") { 'the place for the test is there already; not started'; $f.Close(); return }
  $env:BLOODY_SMOOTH_TEST_CLASSES = $classes; $env:BLOODY_SMOOTH_TEST_OPEN = "$env:BLOODY_SMOOTH_HOME\opened.txt"
  [void](New-Item -Force "HKCU:\$classes\Directory\shell\open\command" -Value 'other.exe "%1"'); [void](New-Item -Force "HKCU:\$classes\Directory\shell\Tab\command" -Value 'tab.exe'); [void](New-Item -Force "HKCU:\$classes\Drive\shell"); $first = Entries
}
$f.Show(); $f.Activate(); Go ($f.Left + 100) ($f.Top + 60); Press 2 4
if (-not (Test-Path $Exe)) { "FAIL  $Exe is not there"; if ($f) { $f.Close() }; exit 1 }
$p = Start-Process $Exe -PassThru
try {
  [void](Until 4000 { (Bar) -ne $zero }); Rest 1000; $w0 = Wide
  Settings; Check 'the menu opens the settings' (IsOpen); if (-not (IsOpen)) { Shot 'set-fail'; return }
  if ($Part -eq 'update') {
    # $Exe is a copy in a folder of its own, and BLOODY_SMOOTH_TEST_RELEASE a sample release with a newer version.
    Settings; Page 8; Shot 'update-0-privacy'; Page 9; Shot 'update-1-about'; Row 3 780; Rest 1500; [void](Until 6000 { Test-Path "$Exe.new" }); Rest 700; Shot 'update-2-ready'; $was = (Get-FileHash $Exe).Hash
    Check 'nothing is replaced before the click' (-not (Test-Path "$Exe.old1")); Row 3 780; Check 'the old bar ends' ($p.WaitForExit(4000))
    Check 'the new one comes' (Until 15000 { $script:new = @(Get-Process | Where-Object { $_.Path -eq $Exe -and $_.Id -ne $p.Id }); $script:new.Count -and (Mine $script:new[0].Id $none 'Bloody Smooth bar' $true) -ne $zero }); Rest 1500; $p = $script:new | Select-Object -First 1; Shot 'update-3-new'; Check 'from another file' ((Get-FileHash $Exe).Hash -ne $was)
    Settings; Page 9; Shot 'update-4-about'; Row 3 780; Rest 1500; Shot 'update-5-newest'; Keys '{ESC}'; Rest 24000; Check 'the old file is gone' (-not (Test-Path "$Exe.old1"))
  } elseif ($Part -eq 'folders') {
    $script:page = 0; Check 'at first nothing is changed' ((Entries) -eq $first); Shot 'folders-0'
    Row 10; Check 'the switch is on' (Has 'folders=1'); Check 'folders and drives open here' (Until 2000 { Taken }); Shot 'folders-1'; Row 10; Check 'switched off' (Has 'folders=0'); Check 'and all is as it was' (Until 2000 { (Entries) -eq $first })
    Row 11; Check 'archives in another app' (Has 'archives=0'); Shot 'folders-2'; $d = "$env:BLOODY_SMOOTH_HOME\zips"; [void](New-Item -ItemType Directory $d); Set-Content "$d\in.txt" 'inside'; Compress-Archive "$d\in.txt" "$d\a.zip"; Remove-Item "$d\in.txt"
    Row 10; [void](Until 2000 { Taken }); Keys '{ESC}'; Rest 500
    # What Windows does with the command: the path takes the place of %1
    $line = (Opens 'Directory').Replace('%1', $d); $w = Start-Process $Exe -ArgumentList $line.Substring($line.IndexOf('--')) -PassThru; [void](Until 4000 { $w.Refresh(); $w.MainWindowHandle -ne $zero }); Rest 700; Check 'the command opens the folder' ($w.MainWindowTitle -like '*zips*'); $h = $w.MainWindowHandle
    function In-Window($s) { if ([U]::GetForegroundWindow() -ne $h) { Check "the folder window has the keyboard before '$s'" $false; return }; [System.Windows.Forms.SendKeys]::SendWait($s); Rest 500 }
    In-Window '{DOWN}{ENTER}'; Check 'the archive goes to the other app' ((Get-Content $env:BLOODY_SMOOTH_TEST_OPEN -ErrorAction SilentlyContinue) -eq "$d\a.zip"); Settings; $script:page = 0; Row 11; Check 'archives here' (Has 'archives=1'); Keys '{ESC}'; Rest 400
    [void][W]::SetForegroundWindow($h); Rest 300; In-Window '{ENTER}'; $w.Refresh(); Check 'an open window hears of it' ($w.MainWindowTitle -like '*a.zip*'); Check 'and nothing else was opened' (@(Get-Content $env:BLOODY_SMOOTH_TEST_OPEN).Count -eq 1); [void]$w.CloseMainWindow(); Rest 300
    $line = (Opens 'Drive').Replace('%1', 'C:\'); $w = Start-Process $Exe -ArgumentList $line.Substring($line.IndexOf('--')) -PassThru; [void](Until 4000 { $w.Refresh(); $w.MainWindowHandle -ne $zero }); Rest 700; Check 'and a drive, with its backslash before the quote' ($w.MainWindowTitle -like '*C:*' -and $w.MainWindowTitle -notlike '*"*'); [void]$w.CloseMainWindow(); Rest 300
    [void][W]::SendMessageW((Bar), 0x16, [IntPtr]1, $zero); Check 'the end of the session gives folders back' ((Entries) -eq $first)
    Stop-Process -Id $p.Id; Rest 500; Start-Again; Check 'the next start takes them again' (Until 2000 { Taken }); [void][W]::PostMessageW((Bar), 0x10, $zero, $zero); Check 'Quit' ($p.WaitForExit(3000)); Check 'gives them back too' ((Entries) -eq $first)
    Start-Again; [void](Until 2000 { Taken }); Stop-Process -Id $p.Id; Rest 400; Check 'after a sudden end they still open here' (Taken); $t = Get-Content "$env:BLOODY_SMOOTH_HOME\settings.txt"; $t -replace 'folders=1', 'folders=0' | Set-Content "$env:BLOODY_SMOOTH_HOME\settings.txt" -Encoding ASCII; Start-Again; Check 'and a start with the switch off puts all back' (Until 2000 { (Entries) -eq $first })
    Check 'nothing is left of what was kept' (-not (Test-Path 'HKCU:\Software\Bloody Smooth Test Before'))
  } elseif ($Part -eq 'look') {
    Shot 'set-0-general'; Page 1; Shot 'set-1-appearance'
    Row 1 588; Check 'dark' ((Has 'theme=0') -and (Light) -lt 0.4); Row 1 692; Rest 200; Check 'light' ((Has 'theme=1') -and (Light) -gt 0.6); Shot 'set-2-light'
    Row 2 806; Check 'solid' (Has 'background=2'); Shot 'set-3-solid'; $a = Light; $f.BackColor = 'Black'; Row 2 723; Rest 400; Check 'wallpaper' (Has 'background=1'); Shot 'set-4-wallpaper'
    Row 1 588; Rest 200; Shot 'set-5-wallpaper-dark'; Row 2 640; Check 'live' (Has 'background=0')
    Row 3 640; Check 'little tint' ((Has 'tint=4') -or (Has 'tint=5') -or (Has 'tint=6') -or (Has 'tint=7')); Shot 'set-6-tint'; $q = Rect (Bar)
    Go (($q.L + $q.Rt) / 2 + [int]((640 - 440) * $k)) ([U+R]$q | ForEach-Object { $_.T + [int](68 + 28 + 50 + 62 + 22) * $k }); [U]::mouse_event(2, 0, 0, 0, $zero); Rest 60; [U]::mouse_event(1, [int](100 * $k), 0, 0, $zero); Rest 100; [U]::mouse_event(1, 20, 0, 0, $zero); Rest 100; [U]::mouse_event(4, 0, 0, 0, $zero); Rest 200; $script:last = $null
    $v = [int]((Get-Content "$env:BLOODY_SMOOTH_HOME\settings.txt" | Select-String '^tint=(\d+)').Matches[0].Groups[1].Value); Check "the slider follows the pointer ($v)" ($v -gt 30)
    Row 4 (538 + 9 * 31 + 15); Check 'teal' (Has 'accent=9'); Shot 'set-7-teal'
    Row 5 700; Keys 'Georgia'; Check 'typeface' (Has 'typeface=Georgia'); Rest 200; Shot 'set-8-georgia'; Keys '^{BACKSPACE}{ENTER}'; Check 'and back' (Has 'typeface=')
    foreach ($i in 2..8) { Page $i; Rest 100; Shot "set-1$i" }
    Page 6; [U]::mouse_event(0x800, 0, 0, -600, $zero); Rest 200; Shot 'set-19-scrolled'
    # The other windows follow.
    $f.TopMost = $false; Page 8; Row 6 800; [void](Until 3000 { @(Files | Where-Object { $_.MainWindowHandle -ne $zero }).Count -eq 1 }); Rest 700; $w = @(Files)[0]
    Check 'the button shows the folder' ($w -ne $null); Check 'the settings close for it' (-not (IsOpen)); Shot 'set-20-files-dark'
    Settings; $script:page = 1; Page 1; Row 1 692; Keys '{ESC}'; Rest 700; Shot 'set-21-files-light'; $q = Rect $w.MainWindowHandle; Check 'an open folder window turns light too' ((Pixel ($q.L + 40) ($q.T + 60 * $k)).GetBrightness() -gt 0.7)
    [void]$w.CloseMainWindow(); Rest 300; $t = Start-Process $Exe -ArgumentList '--tasks' -PassThru; [void](Until 4000 { $t.Refresh(); $t.MainWindowHandle -ne $zero }); Rest 1500; $q = Rect $t.MainWindowHandle; Check 'so does the task manager' ((Pixel ($q.L + 40 * $k) ($q.T + 60 * $k)).GetBrightness() -gt 0.7); Shot 'set-22-tasks-light'; [void]$t.CloseMainWindow(); Rest 300
  } else {
    Page 2; Row 12; Row 15; Check 'islands go' ((Has 'disk=0') -and (Has 'processor=0')); Keys '{ESC}'; Check 'the keyboard goes back after the menu' (Until 800 { Back }); Check 'the bar is narrower' ((Wide) -lt $w0 - 200); Shot 'act-1-islands'
    Settings; Page 2; Row 12; Row 15; Row 13 835; Check 'the disk island tells the activity' (Has 'disk_activity=1'); Row 26 840; Row 26 790; Check 'icon size' (Has 'icon=30'); Page 0; Row 1; Keys '^{BACKSPACE}'; Keys 'Bo'; Check 'name' (Has 'name=Bo'); Keys '{ENTER}'
    Row 3 724; Check 'the clock turns to 24 hours' (Has 'clock=1'); Row 5; Check 'weeks from Sunday' (Has 'monday=0')
    Row 7; $run = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'; Check 'starts with Windows' ((Get-ItemProperty $run).'Bloody Smooth' -match 'bloody-smooth'); Row 7; Check 'and no longer' (-not (Get-ItemProperty $run).'Bloody Smooth'); Shot 'act-2-general'
    Page 3; Row 2; Row 3; Check 'home parts go' ((Has 'timer=0') -and (Has 'stash=0')); Row 8 835; Check 'focus 90' (Has 'focus=4'); Keys '{ESC}'
    $q = Rect (Bar); Go ($q.L + ($q.Rt - $q.L) * 0.72) ($q.B - 23 * $k); Press 2 4; Rest 500; Check 'the home panel opens' (IsOpen); Shot 'act-3-home'; Keys '{ESC}'; Check 'and gives the keyboard back' (Until 800 { Back })
    Settings; Page 6; Row 1; Row 2; Row 3; Row 4; Row 5; Row 6; Row 7; Check 'all shortcuts off' ((Has 'win_key=0') -and (Has 'win_e=0') -and (Has 'volume_keys=0') -and (Has 'alt_tab=0') -and (Has 'alt_space=0') -and (Has 'win_v=0') -and (Has 'own_tasks=0')); Keys '{ESC}'; Rest 200
    $free = [U]::RegisterHotKey($zero, 9, 1, 0x20); if ($free) { [void][U]::UnregisterHotKey($zero, 9) }; Check 'Alt+Space is free' $free
    Settings; Page 6; Row 4; Row 6; Keys '{ESC}'; Rest 200; AltSpace; Check 'Alt+Space is ours again' (IsOpen -or ([U]::GetForegroundWindow() -eq (Bar))); Keys 'bloody smooth'; Rest 500; Shot 'act-4-search'; Keys '{ENTER}'; Rest 500; Check 'the search opens the settings' (IsOpen); Keys '{ESC}'; Check 'Escape closes them' (-not (IsOpen)); Check 'and gives the keyboard back' (Until 800 { Back })
    WinV; Check 'Win+V is ours again' (IsOpen); Keys '{ESC}'
    Settings; Page 8; Row 2; Check 'nothing copied is remembered' (Has 'clipboard=0'); Go ($f.Left + 60) ($f.Top + 90); Press 2 4; Check 'a click elsewhere closes them' (Until 1000 { -not (IsOpen) })
    Stop-Process -Id $p.Id; Rest 400; $p = Start-Process $Exe -PassThru; [void](Until 4000 { (Bar) -ne $zero }); Rest 1000
    Settings; Page 6; Shot 'act-5-again'; Page 9; Row 5 820; Check 'Quit ends it' ($p.WaitForExit(3000))
  }
  if (-not $p.HasExited) { $x = Get-Process -Id $p.Id; "after use: private $([math]::Round($x.PrivateMemorySize64/1MB,1)) MB, handles $($x.HandleCount)" }
} finally {
  if (-not $p.HasExited) { Stop-Process -Id $p.Id }
  Files | Stop-Process
  if ($Part -eq 'folders') { Remove-Item "HKCU:\$classes" -Recurse -Force; Remove-Item 'HKCU:\Software\Bloody Smooth Test Before' -Recurse -Force -ErrorAction SilentlyContinue }
  [System.Windows.Forms.Cursor]::Position = $old; $f.Close()
}
"$script:bad failed"

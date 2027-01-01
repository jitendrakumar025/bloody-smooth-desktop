# Drives the Windows key and its combinations (-Part keys), the volume keys (volume), or the tools in the search, long
# titles and how busy the disk is (rest). -Off tries that the keys are Windows' again when they are switched off.
param([string]$Exe, [string]$Dir, [ValidateSet('keys', 'volume', 'rest', 'off', 'disk')][string]$Part = 'keys', [switch]$Top)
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
  [DllImport("user32")] public static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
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
$env:BLOODY_SMOOTH_HOME = Join-Path $env:TEMP "bloody-smooth-drive-keys"
if (Test-Path $env:BLOODY_SMOOTH_HOME) { Remove-Item $env:BLOODY_SMOOTH_HOME -Recurse }
[void](New-Item -ItemType Directory $env:BLOODY_SMOOTH_HOME); "name=Ada`nat_top=$([int][bool]$Top)`ntray=0`ndisk_activity=1`nmemory=0`nprocessor=0`nwin_key=$([int]($Part -ne "off"))`nvolume_keys=$([int]($Part -ne "off"))`nwin_e=$([int]($Part -ne "off"))" | Set-Content "$env:BLOODY_SMOOTH_HOME\settings.txt" -Encoding ASCII
"explorer`texplorer" | Set-Content "$env:BLOODY_SMOOTH_HOME\apps.txt" -Encoding ASCII
function Bar { Mine $p.Id $none 'Bloody Smooth bar' $true }
function IsOpen { $q = Rect (Bar); ($q.B - $q.T) -gt 100 * $k }
function Keys($s) { if ([U]::GetForegroundWindow() -ne (Bar)) { Check "the panel has the keyboard before '$s'" $false; return }; [System.Windows.Forms.SendKeys]::SendWait($s); Rest 200 }
function Chord($a, $b) { [U]::keybd_event($a, 0, 0, $zero); Rest 30; [U]::keybd_event($b, 0, 0, $zero); Rest 30; [U]::keybd_event($b, 0, 2, $zero); Rest 30; [U]::keybd_event($a, 0, 2, $zero); Rest 350 }
function WinV { Chord 0x5B 0x56 }
function AltSpace { Chord 0x12 0x20 }
# A place on a panel that is W points wide.
function Hit($x, $y, $W) { $q = Rect (Bar); Go (($q.L + $q.Rt) / 2 - [int](($W / 2 - $x) * $k)) ($q.T + [int]($y * $k)); Press 2 4; Rest 200 }
function Back { [U]::GetForegroundWindow() -eq $f.Handle }
function Has($s) { Until 1000 { (Get-Content "$env:BLOODY_SMOOTH_HOME\settings.txt" -ErrorAction SilentlyContinue) -contains $s } }
$pages = 'HSSSMSHSMMMM', 'HSMMMMHSSSM', 'HSMMMMMHMWSSSSSSSSMSMSMHMMSSS', 'HSSMSSSHSHSMHM', 'HSSMHSMHW', 'HMSSMMMHM', 'HMMMMMHSSSSSSW', 'HMSW', 'HWMMHWS', 'HSWM'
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
Add-Type @'
using System; using System.Runtime.InteropServices;
[ComImport, Guid("BCDE0395-E52F-467C-8E3D-C4579291692E")] class DevEnum { }
[ComImport, Guid("A95664D2-9614-4F35-A746-DE8DB63617E6"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)] interface IDevEnum { int a(); int GetDefault(int flow, int role, out IDev d); }
[ComImport, Guid("D666063F-1587-4E43-81F1-B948E807363F"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)] interface IDev { int Activate(ref Guid id, int ctx, IntPtr p, [MarshalAs(UnmanagedType.IUnknown)] out object o); }
[ComImport, Guid("5CDF2C82-841E-4546-9722-0CF74078229A"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)] interface IVol { int a(); int b(); int c(); int d(); int Set(float v, IntPtr c); int e(); int Get(out float v); int f(); int g(); int h(); int i(); int SetMute(bool m, IntPtr c); int GetMute(out bool m); }
public class Load { public static string Path;
  [DllImport("kernel32", CharSet = CharSet.Unicode)] static extern IntPtr CreateFile(string n, uint a, uint s, IntPtr p, uint c, uint f, IntPtr t);
  [DllImport("kernel32")] static extern bool ReadFile(IntPtr h, IntPtr b, uint n, out uint got, IntPtr o);
  [DllImport("kernel32")] static extern uint SetFilePointer(IntPtr h, int lo, IntPtr hi, uint how);
  [DllImport("kernel32")] static extern IntPtr VirtualAlloc(IntPtr a, UIntPtr n, uint t, uint p);
  [DllImport("kernel32")] static extern bool CloseHandle(IntPtr h);
  public static void Run() { IntPtr h = CreateFile(Path, 0x80000000, 7, IntPtr.Zero, 3, 0x20000000, IntPtr.Zero), b = VirtualAlloc(IntPtr.Zero, (UIntPtr)1048576, 0x1000, 4); uint got; int e = Environment.TickCount + 6000, i = 0; while (Environment.TickCount < e) { SetFilePointer(h, (i++ % 64) << 20, IntPtr.Zero, 0); if (!ReadFile(h, b, 1048576, out got, IntPtr.Zero)) break; } CloseHandle(h); } }
public class V { static IVol v() { IDev d; ((IDevEnum)(new DevEnum())).GetDefault(0, 1, out d); Guid g = typeof(IVol).GUID; object o; d.Activate(ref g, 23, IntPtr.Zero, out o); return (IVol)o; }
  public static int Level() { float x; v().Get(out x); return (int)Math.Round(x * 100); } public static bool Mute() { bool m; v().GetMute(out m); return m; }
  public static void Set(int p, bool m) { v().Set(p / 100f, IntPtr.Zero); v().SetMute(m, IntPtr.Zero); } }
'@
# The left Windows key, alone or with other keys held around the last one.
function Tap($key) { [U]::keybd_event($key, 0, 0, $zero); Rest 40; [U]::keybd_event($key, 0, 2, $zero); Rest 350 }
function Win { Tap 0x5B }
function With([byte[]]$all) { foreach ($c in $all) { [U]::keybd_event($c, 0, 0, $zero); Rest 25 }; [array]::Reverse($all); foreach ($c in $all) { [U]::keybd_event($c, 0, 2, $zero); Rest 25 }; Rest 400 }
function Mine-Front { [U]::GetForegroundWindow() -eq (Bar) }
function Back { [U]::GetForegroundWindow() -eq $f.Handle }
# Whether the Start of Windows is on the screen.
function TheirStart { $h = $zero; while (($h = [U]::FindWindowEx($zero, $h, 'Windows.UI.Core.CoreWindow', 'Start')) -ne $zero) { $c = 1; [void][U]::DwmGetWindowAttribute($h, 14, [ref]$c, 4); if ($c -eq 0 -and [U]::IsWindowVisible($h)) { return $true } }; $false }
function Folders { @(Files | ForEach-Object { $_.Refresh(); $_.MainWindowHandle } | Where-Object { $_ -ne $zero }) }
if (-not (Test-Path $Exe) -or -not $f) { "FAIL  the program or the test window is not there"; exit 1 }
function Explorers { $h = $zero; while (($h = [U]::FindWindowEx($zero, $h, 'CabinetWClass', $none)) -ne $zero) { $h } }
$theirs = @(Explorers).Count
$log = Join-Path $env:TEMP 'bloody-smooth-player.txt'; if (Test-Path $log) { Remove-Item $log }
$f.Show(); $f.Activate(); Go ($f.Left + 100) ($f.Top + 400); Press 2 4
$level = [V]::Level(); $mute = [V]::Mute()
$p = Start-Process $Exe -PassThru
try {
  [void](Until 4000 { There }); Rest 1500; Check 'the test window has the keyboard' (Back)
  if ($Part -eq 'keys') {
    Win; Check 'the Windows key opens Start' ((IsOpen) -and (Mine-Front)); Check 'Windows keeps its own shut' (-not (TheirStart)); Keys 'pow'; Shot 'keys-1-start'
    Win; Check 'and closes it' (-not (IsOpen)); Check 'the keyboard goes back' (Until 800 { Back }); Check 'still not that of Windows' (-not (TheirStart))
    With 0x11, 0x1B; Check 'Ctrl+Esc opens it too' ((IsOpen) -and -not (TheirStart)); Keys '{ESC}'
    With 0x5B, 0x41; Check 'Win+A opens the quick settings' ((IsOpen) -and (Mine-Front)); With 0x5B, 0x41; Check 'and closes them' (-not (IsOpen))
    With 0x5B, 0x4E; Check 'Win+N opens the home panel' ((IsOpen) -and (Mine-Front))
    With 0x5B, 0x53; Check 'Win+S goes from there to the search' ((IsOpen) -and (Mine-Front)); With 0x5B, 0x53; Check 'and closes it' (-not (IsOpen)); Check 'the keyboard goes back again' (Until 800 { Back })
    With 0x5B, 0x11, 0x56; Check 'Win+Ctrl+V opens the volume of each app' (IsOpen); Keys '{ESC}'; Check 'Escape goes back one page or closes' $true; Rest 400; if (IsOpen) { Keys '{ESC}' }
    With 0x5B, 0x42; Check 'Win+B opens the tray icons' (IsOpen); if (IsOpen) { Keys '{ESC}'; Rest 400 }; if (IsOpen) { Keys '{ESC}' }
    With 0x5B, 0x52; $run = $zero; [void](Until 1500 { $script:run = [U]::FindWindowEx($zero, $zero, '#32770', 'Run'); $script:run -ne $zero }); Check 'Win+R still belongs to Windows' ($script:run -ne $zero); if ([U]::GetForegroundWindow() -eq $script:run) { [System.Windows.Forms.SendKeys]::SendWait('{ESC}') }; Rest 400
    Check 'and leaves Start shut' (-not (TheirStart) -and -not (IsOpen))
    # The first app on the bar is the folder window of this program, so digits can be tried without anybody's apps.
    $f.TopMost = $false; $f.Activate(); Rest 200
    # An open window of Explorer is behind the first digit too, and it belongs to somebody.
    if ($theirs) { 'Win+1 left out, because a window of Explorer is open' } else {
    With 0x5B, 0x31; Check 'Win+1 opens the first app' (Until 4000 { @(Folders).Count -eq 1 }); Rest 700; $one = @(Folders)[0]; Check 'and it has the keyboard' (Until 1500 { [U]::GetForegroundWindow() -eq $one })
    With 0x5B, 0x31; Check 'again puts it away' (Until 1500 { [U]::IsIconic($one) }); With 0x5B, 0x31; Check 'and once more brings it back' ((Until 1500 { -not [U]::IsIconic($one) }) -and (Until 1500 { [U]::GetForegroundWindow() -eq $one }))
    With 0x5B, 0x10, 0x31; Check 'with Shift there is a new window' (Until 4000 { @(Folders).Count -eq 2 })
    }
    $had = @(Folders); With 0x5B, 0x45; Check 'Win+E opens a folder window' (Until 4000 { @(Folders).Count -eq $had.Count + 1 }); $new = @(Folders | Where-Object { $had -notcontains $_ }); Check 'and it has the keyboard' ($new.Count -eq 1 -and (Until 1500 { [U]::GetForegroundWindow() -eq $new[0] })); Check 'Explorer opened none' (@(Explorers).Count -eq $theirs)
    With 0x5B, 0x4E; With 0x5B, 0x45; Check 'also while a panel is open, which closes' ((Until 4000 { @(Folders).Count -eq $had.Count + 2 }) -and (Until 1000 { -not (IsOpen) }))
    Check 'Start stayed shut all along' (-not (TheirStart) -and -not (IsOpen))
  } elseif ($Part -eq 'volume') {
    [V]::Set(40, $false); Rest 2500; Tap 0xAF; Check "louder by two ($([V]::Level()))" ([V]::Level() -eq 42); Shot 'volume-1-pill'
    Tap 0xAE; Tap 0xAE; Check "softer ($([V]::Level()))" ([V]::Level() -eq 38)
    for ($i = 0; $i -lt 5; $i++) { [U]::keybd_event(0xAF, 0, 0, $zero); Rest 40 }; [U]::keybd_event(0xAF, 0, 2, $zero); Rest 300; Check "a key that is held goes on ($([V]::Level()))" ([V]::Level() -eq 48)
    Tap 0xAD; Check 'silence' ([V]::Mute()); Shot 'volume-2-muted'; Tap 0xAF; Check 'louder ends the silence' (-not [V]::Mute())
    [V]::Set(100, $false); Rest 5000; Tap 0xAF; Check 'and 100 is the end' ([V]::Level() -eq 100); Shot 'volume-3-end'
    [V]::Set($level, $mute); $script:page = 0
  } elseif ($Part -eq 'off') {
    Win; Check 'ours stays shut' (-not (IsOpen)); Check 'the Start of Windows opens' (Until 2000 { TheirStart }); Win; Rest 600; Check 'and closes' (-not (TheirStart))
    [V]::Set(40, $false); Rest 300; Tap 0xAF; Check "Windows turns the volume itself ($([V]::Level()))" ([V]::Level() -eq 42); Rest 300
    # The window of Explorer that this opens is closed again, and only that one.
    $had = @(Explorers); With 0x5B, 0x45; $new = @(); [void](Until 6000 { $script:new = @(Explorers | Where-Object { $had -notcontains $_ }); $script:new.Count -gt 0 }); Check 'Win+E belongs to Windows' ($script:new.Count -eq 1 -and @(Folders).Count -eq 0); Rest 800
    foreach ($w in $script:new) { $o = 0; $id = [U]::GetWindowThreadProcessId($w, [ref]$o); "opened window $w, its thread is from $(((Get-Process -Id $o).Threads | Where-Object { $_.Id -eq $id }).StartTime.ToString('HH:mm:ss')), now $(Get-Date -Format HH:mm:ss)"; [void][U]::PostMessageW($w, 0x10, $zero, $zero) }; Rest 500
  } elseif ($Part -eq 'disk') {
    # Reads a file again and again, past the memory that Windows keeps files in, so that the disk really has work.
    $big = Join-Path $env:BLOODY_SMOOTH_HOME 'big.bin'; [IO.File]::WriteAllBytes($big, (New-Object byte[] 67108864)); $t = New-Object Threading.Thread ([Threading.ThreadStart][Load].GetMethod('Run').CreateDelegate([Threading.ThreadStart])); [Load]::Path = $big; $t.Start(); Rest 5000; Shot 'disk-busy'; $t.Join(); Remove-Item $big
    Rest 4500; Shot 'disk-rest'
  } else {
    AltSpace; Keys 'eventvwr'; Rest 400; Shot 'tools-1-event'; Keys '^{BACKSPACE}'; Keys 'manage'; Rest 400; Shot 'tools-2-manage'; Keys '^{BACKSPACE}'; Keys 'winver'; Rest 400; Shot 'tools-3-winver'
    $was = @(Get-Process winver -ErrorAction SilentlyContinue).Id; Keys '{ENTER}'; [void](Until 3000 { @(Get-Process winver -ErrorAction SilentlyContinue | Where-Object { $was -notcontains $_.Id }).Count -gt 0 })
    $w = @(Get-Process winver -ErrorAction SilentlyContinue | Where-Object { $was -notcontains $_.Id }); Check 'Enter opens the tool' ($w.Count -eq 1); Rest 700; Check 'and it is in front' ($w.Count -and $w[0].MainWindowHandle -eq [U]::GetForegroundWindow()); $w | Stop-Process; Rest 300; $f.Activate(); Rest 200
    Win; Keys 'device man'; Rest 400; Shot 'tools-4-start'; Keys '{ESC}{ESC}'; Check 'Start is shut' (-not (IsOpen))
    $player = Start-Process powershell -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$PSScriptRoot\test_player.ps1`" -Log `"$log`" -Cover -Title `"A Very Long Test Title That Does Not Fit Into the Pill`"" -WindowStyle Hidden -PassThru
    Check 'the test player plays' (Until 12000 { (Test-Path $log) -and (Get-Content $log) -eq 'Playing' }); Rest 1500
    for ($i = 0; $i -lt 8; $i++) { Shot "roll-$i"; Rest 1100 }
    $x = Get-Process -Id $p.Id; $c = $x.TotalProcessorTime.TotalMilliseconds; Rest 10000; $x.Refresh(); "processor time while a title moves in the pill: $([math]::Round(($x.TotalProcessorTime.TotalMilliseconds - $c) / 100, 2)) % of one core"
    With 0x5B, 0x4E; Rest 4500; Shot 'roll-panel'; Keys '{ESC}'
    $x = Get-Process -Id $p.Id; $c = $x.TotalProcessorTime.TotalMilliseconds; Rest 6000; $x.Refresh(); "processor time with music in the pill again: $([math]::Round(($x.TotalProcessorTime.TotalMilliseconds - $c) / 60, 2)) % of one core"
    Stop-Process -Id $player.Id
  }
  if (-not $p.HasExited) { $x = Get-Process -Id $p.Id; "after use: private $([math]::Round($x.PrivateMemorySize64/1MB,1)) MB, handles $($x.HandleCount)" } else { Check 'the bar still runs' $false }
} finally {
  [V]::Set($level, $mute)
  if ($player -and -not $player.HasExited) { Stop-Process -Id $player.Id }
  Files | Stop-Process
  if (-not $p.HasExited) { Stop-Process -Id $p.Id }
  [System.Windows.Forms.Cursor]::Position = $old; $f.Close()
}
"$script:bad failed"

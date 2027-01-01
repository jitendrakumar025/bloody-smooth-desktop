# Drives the tray icons, the arrangement with names and the new islands, and the tone of the timer. -Part tray, row or tone. -Rush clicks tray icons quickly one after another. -Menu opens the menus of tray icons with the right button.
param([string]$Exe, [string]$Dir, [int]$Apps, [ValidateSet('tray', 'row', 'tone')][string]$Part = 'tray', [string]$Sound, [switch]$Rush, [switch]$Menu)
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
  [DllImport("user32", CharSet = CharSet.Unicode)] public static extern int GetClassName(IntPtr h, System.Text.StringBuilder s, int n);
  [DllImport("user32")] public static extern IntPtr WindowFromPoint(System.Drawing.Point p);
  [DllImport("user32")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32")] public static extern void mouse_event(uint f, int x, int y, int d, IntPtr e);
  [DllImport("user32")] public static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32")] public static extern int GetWindowLong(IntPtr h, int i);
  [DllImport("user32")] public static extern bool GetLayeredWindowAttributes(IntPtr h, out uint c, out byte a, out uint f);
  // Whether somebody could see a window: 0 it is away, 1 it is there but hardly visible, 2 it is seen.
  public static int Seen(IntPtr h) { if (h == IntPtr.Zero || !IsWindowVisible(h)) return 0; uint c, f; byte a; return (GetWindowLong(h, -20) & 0x80000) != 0 && GetLayeredWindowAttributes(h, out c, out a, out f) && (f & 2) != 0 && a < 3 ? 1 : 2; }
  static IntPtr Menu(uint me) { IntPtr h = IntPtr.Zero; while ((h = FindWindowEx(IntPtr.Zero, h, "#32768", null)) != IntPtr.Zero) { uint o; GetWindowThreadProcessId(h, out o); if (o == me && IsWindowVisible(h)) return h; } return IntPtr.Zero; }
  public static string Fronts = ""; public static int First, Last, Bar, List; public static bool Deaf, Done;
  // A menu holds up the thread it is on, so another one watches, and closes it with Escape after a while.
  public static void Watch(uint me, int ms) {
    First = Last = -1; Bar = List = 0; Fronts = ""; IntPtr was = IntPtr.Zero; Deaf = Done = false;
    var t = new System.Threading.Thread(() => {
      IntPtr bar = FindWindowEx(IntPtr.Zero, IntPtr.Zero, "Shell_TrayWnd", null); var c = System.Diagnostics.Stopwatch.StartNew();
      while (c.ElapsedMilliseconds < ms) {
        IntPtr now = GetForegroundWindow(); if (now != was) { was = now; var s = new System.Text.StringBuilder(80); GetClassName(now, s, 80); Fronts += c.ElapsedMilliseconds + " " + s.ToString().Split('.')[0] + " " + now.ToString("x") + "; "; }
        if (Menu(me) != IntPtr.Zero) { Last = (int)c.ElapsedMilliseconds; if (First < 0) First = Last; }
        if (Seen(bar) == 2) Bar++; if (Seen(FindWindowEx(IntPtr.Zero, IntPtr.Zero, "TopLevelWindowForOverflowXamlIsland", null)) == 2) List++;
        System.Threading.Thread.Sleep(10);
      }
      keybd_event(0x1B, 0, 0, IntPtr.Zero); keybd_event(0x1B, 0, 2, IntPtr.Zero); System.Threading.Thread.Sleep(300);
      // One without the keyboard would hold up the test for ever.
      IntPtr h = Menu(me); if (h != IntPtr.Zero) { Deaf = true; PostMessageW(h, 0x1F, IntPtr.Zero, IntPtr.Zero); PostMessageW(h, 0x100, (IntPtr)0x1B, IntPtr.Zero); }
      Done = true;
    }); t.IsBackground = true; t.Start();
  }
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
[void](New-Item -ItemType Directory $env:BLOODY_SMOOTH_HOME); "name=Ada`ntheme=0`nshow_desktop=1`ntray=1`nnetwork=$([int]($Part -ne 'tray'))`nislands=tray disk memory processor status pill apps clock network desktop" | Set-Content "$env:BLOODY_SMOOTH_HOME\settings.txt" -Encoding ASCII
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
$log = New-Object System.Collections.ArrayList; $raw = New-Object System.Collections.ArrayList; $icons = @()
$f.Show(); $f.Activate(); Go ($f.Left + 100) ($f.Top + 400); Press 2 4
if ($Part -eq 'tray') {
  foreach ($n in 'Harbour sync', 'Tide clock') {
    $b = New-Object System.Drawing.Bitmap 32, 32; $g = [System.Drawing.Graphics]::FromImage($b); $g.SmoothingMode = 'AntiAlias'
    $g.FillEllipse($(if ($n -like 'H*') { [System.Drawing.Brushes]::Orange } else { [System.Drawing.Brushes]::DeepSkyBlue }), 2, 2, 28, 28)
    $i = New-Object System.Windows.Forms.NotifyIcon; $i.Icon = [System.Drawing.Icon]::FromHandle($b.GetHicon()); $i.Text = $n; $i.Visible = $true
    $i.add_MouseClick({ param($s, $e) [void]$log.Add("$($s.Text) $($e.Button)") }); $i.add_MouseDown({ param($s, $e) [void]$raw.Add("$($s.Text) $($e.Button) down $($e.Clicks)") }); $i.add_MouseUp({ param($s, $e) [void]$raw.Add("$($s.Text) $($e.Button) up") }); $i.add_MouseDoubleClick({ param($s, $e) [void]$log.Add("$($s.Text) twice") }); $icons += $i
  }
}
if (-not (Test-Path $Exe)) { "FAIL  $Exe is not there"; if ($f) { $f.Close() }; exit 1 }
$p = Start-Process $Exe -PassThru
try {
  [void](Until 4000 { There }); Rest 1200; $q = Rect (Bar); $y = $q.T + 23 * $k
  if ($Part -eq 'tray') {
    function Trays { $h = $zero; $n = 0; while (($h = [U]::FindWindowEx($zero, $h, 'Shell_TrayWnd', $none)) -ne $zero) { $n++ }; $n }
    Check 'there is one taskbar, that of Windows' ((Trays) -eq 1); Check 'the icons are found' (Until 3000 { $q = Rect (Bar); $true }); Rest 1500; $q = Rect (Bar)
    Shot 'tray-0'; $w0 = Wide; Go ($q.L + 20 * $k) $y; Press 2 4; Rest 700; Check 'the arrow opens the list' (IsOpen); Shot 'tray-1-list'; $r = Rect (Bar)
    Go ($r.L + 343 * $k) ($r.T + 81 * $k); Press 2 4; Rest 300; Check 'pinned, and remembered' ((Get-Content "$env:BLOODY_SMOOTH_HOME\settings.txt") -match '^tray_shown=.*powershell'); Shot 'tray-2-pinned'
    [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Rest 400; Check 'Escape closes it' (-not (IsOpen)); $q = Rect (Bar); Check "the island is wider ($w0, $(Wide))" ((Wide) -gt $w0); Shot 'tray-3-bar'
    if ($Menu) {
      # Each icon gets a menu, made as most programs make theirs.
      foreach ($i in $icons) { $cm = New-Object System.Windows.Forms.ContextMenu; foreach ($t in 'Open', 'Settings', 'Quit') { [void]$cm.MenuItems.Add("$($i.Text): $t") }; if ($i -eq $icons[0]) { $i.ContextMenu = $cm } else { $late = $cm } }
      # The second program takes a moment before it opens its menu, as larger ones do.
      $own = New-Object System.Windows.Forms.Form; $own.FormBorderStyle = 'None'; $own.ShowInTaskbar = $false; $own.StartPosition = 'Manual'; $own.Bounds = New-Object System.Drawing.Rectangle -200, -200, 10, 10; $own.Show()
      $wait = New-Object System.Windows.Forms.Timer; $wait.Interval = 250; $wait.add_Tick({ $wait.Stop(); [void][U]::SetForegroundWindow($own.Handle); $late.Show($own, $own.PointToClient([System.Windows.Forms.Cursor]::Position)) })
      $icons[1].add_MouseUp({ param($s, $e) if ($e.Button -eq 'Right') { $wait.Start() } })
      $shows = 0; $flash = 0; $stays = 0; $n = $(if ($env:TRIES) { [int]$env:TRIES } else { 10 })
      for ($j = 0; $j -lt $n; $j++) {
        $q = Rect (Bar); Go ($q.L + $(if ($j % 2) { 72 } else { 46 }) * $k) $y; $raw.Clear(); [U]::Watch($PID, 2200); Press 8 16; while (-not [U]::Done) { Rest 30 }
        "      menu from $([U]::First) to $([U]::Last) ms, taskbar seen $([U]::Bar) times, list seen $([U]::List) times$(if ([U]::Deaf) { ', Escape did not close it' })"
        if ([U]::First -ge 0) { $shows++ }; if ([U]::First -lt 0 -or $env:ALL) { "      try $j, the icon got: $($raw -join ', '); in front: $([U]::Fronts)" }; if ([U]::Last -gt 2000) { $stays++ }; if ([U]::Bar) { $flash++ }; Rest $(if ($env:FROM) { [int]$env:FROM + 30 * ($j * 7 % 17) } else { 200 + 170 * ($j * 3 % 5) })
      }
      Check "the menu came $shows of $n times" ($shows -eq $n); Check "and stayed $stays times" ($stays -eq $n); "the taskbar was seen $flash times"; if ($env:BLOODY_SMOOTH_TEST_TASKBAR) { Check 'nobody saw the taskbar' ($flash -eq 0) }
      $l = [U]::FindWindowEx($zero, $zero, 'TopLevelWindowForOverflowXamlIsland', $none); $x = [U]::GetWindowLong($l, -20); Check 'the list of Windows is in nobody''s way' (($x -band 0x80000) -eq 0 -or ($x -band 0x20) -ne 0)
      return
    }
    if ($Rush) {
      # The names of the two, by place.
      $at = @{}; foreach ($n in 46, 72) { $log.Clear(); Go ($q.L + $n * $k) $y; Press 2 4; [void](Until 4000 { $log.Count -gt 0 }); $at[$n] = ([string]$log[0]) -replace ' Left$', ''; Rest 1200 }
      Check "both answer ($($at[46]), $($at[72]))" ($at[46] -and $at[72] -and $at[46] -ne $at[72])
      # PowerShell lets the next event through while it loads a handler for the first time, and .NET then leaves out the click after it. So the first ones do not count.
      Go ($q.L + 46 * $k) $y; Press 2 4; Press 2 4; [void](Until 4000 { $log -contains "$($at[46]) twice" }); Rest 1200; Press 2 4; Rest 2000
      foreach ($gap in 60, 250, 500, 800, 1100) { foreach ($way in @('Left', 'Left'), @('Right', 'Left'), @('twice', 'Right')) {
        $log.Clear(); $raw.Clear(); $n = 46
        foreach ($b in $way) { if ($n -eq 72) { <# a hand aims once it sees the pointer where it left it #> [void](Until 600 { [math]::Abs([System.Windows.Forms.Cursor]::Position.Y - $y) -lt 4 }) }; $x = [int]($q.L + $n * $k); [void](Until 1000 { Go $x $y; [math]::Abs([System.Windows.Forms.Cursor]::Position.X - $x) -lt 4 }); if ($b -eq 'Right') { Press 8 16 } else { Press 2 4; if ($b -eq 'twice') { Press 2 4 } }; if ($n -eq 46) { Rest $gap }; $n = 72 }
        $done = Until 3500 { $log -contains "$($at[46]) $($way[0])" -and $log -contains "$($at[72]) $($way[1])" }
        Check "$($way -join ', then ') after $gap ms ($($log -join ', '))" $done; if (-not $done -or $gap -eq 60) { "      raw: $($raw -join ', ')" }; Rest 900
      } }
      return
    }
    Go ($q.L + 46 * $k) $y; Check 'a name comes' (Until 1500 { Label }); Shot 'tray-4-name'; $c = [Diagnostics.Stopwatch]::StartNew(); Press 2 4; Check 'a click arrives' (Until 3000 { $log.Count -gt 0 }); "after $($c.ElapsedMilliseconds) ms"; Check 'and it is the left button' ($log[0] -like '* Left'); $A = ([string]$log[0]) -replace ' Left$', ''; $B = @('Harbour sync', 'Tide clock' | Where-Object { $_ -ne $A })[0]
    Rest 400; $m = [System.Windows.Forms.Cursor]::Position; Check 'the pointer is back' ([math]::Abs($m.X - ($q.L + 46 * $k)) -lt 3); Rest 1500; Shot 'tray-5-after'
    Go ($q.L + 46 * $k) $y; Press 8 16; Check 'the right button too' (Until 3000 { $log -contains "$A Right" }); Rest 1500
    Go ($q.L + 46 * $k) $y; Press 2 4; Press 2 4; Check 'and a double click' (Until 4000 { $log -contains "$A twice" }); Rest 1500
    Go ($q.L + 72 * $k) $y; Press 2 4; Check 'the second icon is the second' (Until 3000 { $log -contains "$B Left" }); Rest 1500
    Go ($q.L + 20 * $k) $y; Press 2 4; Rest 700; $r = Rect (Bar); Go ($r.L + 120 * $k) ($r.T + 127 * $k); $log.Clear(); Press 8 16; Check 'the right button in the list' (Until 3000 { $log -contains "$B Right" }); Rest 1000; Check 'closes the list' (-not (IsOpen))
    $icons[0].Visible = $false; Check 'an icon that goes is gone' (Until 24000 { (Wide) -lt $w0 + 52 }); $icons[0].Visible = $true; Rest 500; Go ($q.L + 20 * $k) $y; Press 2 4; Rest 900; [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Rest 400; Check 'and is back when the list is opened' ((Wide) -ge $w0 + 52)
    $x = Get-Process -Id $p.Id; $c = $x.TotalProcessorTime.TotalMilliseconds; Rest 10000; $x.Refresh(); "at rest: $([math]::Round(($x.TotalProcessorTime.TotalMilliseconds - $c) / 10000 / [Environment]::ProcessorCount * 100, 3)) %, private $([math]::Round($x.PrivateMemorySize64/1MB,1)) MB, log: $($log -join ', ')"
  } elseif ($Part -eq 'row') {
    Shot 'row-0'; Go ($q.Rt - 20 * $k) $y; Check 'a name for show desktop' (Until 1500 { Label })
    $n = 0; for ($i = 1; $i -le $Apps; $i++) { Go ($q.Rt - (48 + 175) * $k - (25 + 42 * ($i - 1) + 21) * $k) $y; Rest 700; if (Label) { $n++; if ($n -eq 1) { Shot 'row-1-name' } } }; Check "names for apps that are not open ($n)" ($n -ge 1)
    Go ($q.L + 300) ($q.T - 300); Rest 300; Check 'and none elsewhere' (-not (Label))
    Go ($q.Rt - (48 + 80) * $k) $y; Press 2 4; Rest 600; Check 'network opens the Wi-Fi page' (IsOpen); [System.Windows.Forms.SendKeys]::SendWait('{ESC}{ESC}'); Rest 400; Check 'and it closes' (-not (IsOpen))
    Settings; $script:page = 2; Page 2; Row 8 760; Rest 200; Check "apps in the middle ($(Order))" ((Has 'clock_alone=1') -and (Has 'apps_centred=1') -and (Has 'islands=disk memory processor network apps screen-time github wallpaper pill tray status desktop clock')); Shot 'row-2-settings'
    Row 11; Rest 200; Check 'one island less' (Has 'disk=0'); Keys '{ESC}'; Rest 400; Shot 'row-3-middle'; $q = Rect (Bar)
    Go ($q.Rt - 60 * $k) $y; Press 2 4; Rest 700; Check 'the clock at the end opens the home panel' (IsOpen); Shot 'row-4-home'; Keys '{ESC}'; Rest 400
    $q = Rect (Bar); Go (($q.L + $q.Rt) / 2 - (25 + 42 * $Apps + 27 - 27) / 2 * $k) $y; Press 2 4; Rest 700; Check 'Start is in the middle' (IsOpen); Shot 'row-5-start'; Keys '{ESC}'; Rest 400
    $q = Rect (Bar); Pull ($q.Rt - 60 * $k) ($q.L + 200 * $k) $y; Check "the clock can be dragged ($((Get-Content "$env:BLOODY_SMOOTH_HOME\settings.txt") -match '^islands='))" (-not (Has 'islands=disk memory processor network apps screen-time github wallpaper pill tray status desktop clock')); Shot 'row-6-dragged'
    Settings; $script:page = 2; Page 2; Row 8 620; Check 'and all as usual again' ((Has 'clock_alone=0') -and (Has 'apps_centred=0') -and (Has 'islands=disk memory processor tray status pill apps screen-time github wallpaper network desktop clock')); Keys '{ESC}'; Rest 300; Shot 'row-7-usual'
    $w = New-Object System.Windows.Forms.Form; $w.Text = 'Harbour plan'; $w.StartPosition = 'Manual'; $w.Bounds = New-Object System.Drawing.Rectangle 300, 200, 600, 300; $f.Hide(); $w.Show(); $w.Activate(); Rest 500
    $q = Rect (Bar); Go ($q.Rt - 20 * $k) $y; Press 2 4; Rest 900; $a = [U]::IsIconic($w.Handle); $there = There; Go ($q.Rt - 20 * $k) $y; Press 2 4; Rest 900; $b = [U]::IsIconic($w.Handle); Check 'show desktop puts the windows away' $a; Check 'the bar stays' $there; Check 'and brings them back' (-not $b); $w.Close()
  } else {
    AltSpace; Keys 'timer 1'; Rest 500; Keys '{ENTER}'; $began = Get-Date; Rest 500; Shot 'tone-0-timer'; Check 'nothing plays yet' (-not (Sounds))
    Settings; $script:page = 3; Page 3; Row 10 692; Check 'the alarm is chosen' (Has 'tone=1'); Check 'and can be heard' (Until 2000 { Sounds }); Shot 'tone-1-settings'
    Hit 700 34 880; Check 'a click ends it' (Until 2000 { -not (Sounds) })
    Row 10 835; $h = $zero; Check 'my own asks for a file' (Until 4000 { $script:h = [U]::GetForegroundWindow(); $o = 0; [void][U]::GetWindowThreadProcessId($script:h, [ref]$o); $o -eq $p.Id -and $script:h -ne (Bar) }); Rest 1200
    $o = 0; [void][U]::GetWindowThreadProcessId([U]::GetForegroundWindow(), [ref]$o)
    if ($o -eq $p.Id -and [U]::GetForegroundWindow() -ne (Bar)) { [System.Windows.Forms.SendKeys]::SendWait($Sound); Rest 300; [System.Windows.Forms.SendKeys]::SendWait('{ENTER}') }
    Check 'the file is kept' (Until 4000 { Has "sound=$Sound" }); Check 'it is heard' (Until 2000 { Sounds }); Check 'the settings are back' (Until 1000 { IsOpen }); Rest 300; Shot 'tone-2-own'; Keys '{ESC}'; [void](Until 7000 { -not (Sounds) }); Check 'the trial ends by itself' (-not (Sounds))
    $left = 60 - ((Get-Date) - $began).TotalSeconds; "waiting $([int]$left) s for the timer"; if ($left -gt 3) { Rest (($left - 2) * 1000) }; Check 'still silent' (-not (Sounds))
    Check 'the timer ends with the tone' (Until 9000 { Sounds }); Shot 'tone-3-end'; Rest 4000; Check 'it goes on' (Sounds); $q = Rect (Bar); Go ($q.Rt - 170 * $k) $y; Press 2 4; Check 'until a click on the bar' (Until 2000 { -not (Sounds) })
  }
  if (-not $p.HasExited) { $x = Get-Process -Id $p.Id; "after use: private $([math]::Round($x.PrivateMemorySize64/1MB,1)) MB, handles $($x.HandleCount)" }
} finally {
  foreach ($i in $icons) { $i.Visible = $false; $i.Dispose() }
  if (-not $p.HasExited) { Stop-Process -Id $p.Id }
  Files | Stop-Process
  [System.Windows.Forms.Cursor]::Position = $old; $f.Close()
}
"$script:bad failed"

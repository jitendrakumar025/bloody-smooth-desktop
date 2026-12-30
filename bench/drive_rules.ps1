# Uses the history and the rules of the task manager with real keys and clicks. Rules are only made for samples of its own.
param([string]$Exe, [string]$Dir, [int]$Apps, [switch]$Light)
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

$work = Join-Path $env:TEMP 'bloody-smooth-drive-rules'; [void](New-Item -ItemType Directory -Force $work)
$env:BLOODY_SMOOTH_HOME = "$work\home"

$load = Join-Path $PSScriptRoot '..\.tools\harbour.exe'
Remove-Item "$work\home" -Recurse -Force -ErrorAction SilentlyContinue; [void](New-Item -ItemType Directory -Force "$work\home")
$sample = "$work\harboursample.exe"; Copy-Item $load $sample -Force
"name=Ada$([char]10)theme=$([int][bool]$Light)" | Set-Content "$work\home\settings.txt" -Encoding ASCII
$rulesFile = "$work\home\rules.txt"; $day = { param($n) (Get-Date).AddDays(-$n).ToString('yyyyMMdd') }
[IO.File]::WriteAllText("$work\home\history.txt", ("{0}`t5400000`t734003200`t419430400`tC:\Harbour\harbour photos.exe`n{1}`t912000`t52428800`t157286400`tC:\Harbour\harbour letters.exe`n{2}`t61000`t10485760`t94371840`tC:\Harbour\harbour plan.exe`n" -f (& $day 20), (& $day 3), (& $day 1)))
function RulesNow { if (Test-Path $rulesFile) { [IO.File]::ReadAllText($rulesFile) } else { '' } }
$idle = Start-Process $sample 'idle' -WindowStyle Hidden -PassThru; $busy = $null
function Class($q) { $q.Refresh(); "$($q.PriorityClass)" }
$f.Show(); $f.Activate(); Go ($f.Left + 100) ($f.Top + 60); Press 2 4
if (-not (Test-Path $Exe)) { "FAIL  $Exe is not there"; if ($f) { $f.Close() }; exit 1 }
$p = Start-Process $Exe -PassThru
$w = $null; $tm = $null
function Bar { Mine $p.Id $none 'Bloody Smooth bar' $true }
function IsOpen { $q = Rect (Bar); ($q.B - $q.T) -gt 100 * $k }
function Down($v) { [U]::keybd_event($v, 0, 0, $zero); Rest 25 }
function Up($v) { [U]::keybd_event($v, 0, 2, $zero); Rest 25 }
function Tap($v) { Down $v; Up $v }
# Letters and keys that act may only go to our own switcher.
function Ours { if ([U]::GetForegroundWindow() -eq (Bar)) { return $true }; $g = [U]::GetForegroundWindow(); $o = 0; [void][U]::GetWindowThreadProcessId($g, [ref]$o); Write-Host "FAIL  no keyboard for the switcher (open $(IsOpen), in front: $((Get-Process -Id $o).Name) '$(if ($o -eq $w.Id -or $o -eq $PID) { Front })')"; $script:bad++; $false }
function Word($s) { if (-not (Ours)) { return }; foreach ($c in $s.ToUpper().ToCharArray()) { Tap ([byte]$c) }; Rest 250 }
function Front { $s = New-Object System.Text.StringBuilder 200; [void][U]::GetWindowText([U]::GetForegroundWindow(), $s, 200); $s.ToString() }
function Popup { $m = $zero; while (($m = [U]::FindWindowEx($zero, $m, '#32768', $none)) -ne $zero) { $o = 0; [void][U]::GetWindowThreadProcessId($m, [ref]$o); if ($o -eq $tm.Id -and [U]::IsWindowVisible($m)) { return $true } }; $false }
# Goes through an open menu with the arrow keys. Down moves to the next line that is no separator.
function Choose([int[]]$downs) { if (-not (Until 1500 { Popup })) { Check 'the menu opens' $false; return }; Rest 150
  for ($i = 0; $i -lt $downs.Count; $i++) { foreach ($j in 1..$downs[$i]) { if ($downs[$i]) { Tap 0x28 } }; Rest 80; if ($i -eq $downs.Count - 1) { if ($script:look) { Shoot $script:look; $script:look = $null }; Tap 0x0D } else { Tap 0x27; Rest 150 } }; Rest 500; Check 'and closes' (-not (Popup)) }
try {
  [void](Until 4000 { (Bar) -ne $zero }); Rest 800
  Down 0x11; Down 0x10; Tap 0x1B; Up 0x10; Up 0x11
  $name = [IO.Path]::GetFileNameWithoutExtension($Exe)
  [void](Until 4000 { $script:tm = Get-Process $name -ErrorAction SilentlyContinue | Where-Object { $_.Id -ne $p.Id -and $_.Path -eq (Resolve-Path $Exe).Path } | Select-Object -First 1; $script:tm })
  Check 'the task manager opens' ($script:tm -and (Until 3000 { (Mine $tm.Id $none 'Task Manager' $true) -ne $zero })); $h = Mine $tm.Id $none 'Task Manager' $true
  Check 'it is in front' (Until 1500 { [U]::GetForegroundWindow() -eq $h }); [void][U]::SetWindowPos($h, [IntPtr](-1), 0, 0, 0, 0, 3)
  function Ours { [U]::GetForegroundWindow() -eq $h }
  function Shoot($name) { $q = New-Object U+R; [void][U]::DwmRect($h, 9, [ref]$q, 16); $b = New-Object System.Drawing.Bitmap ($q.Rt - $q.L), ($q.B - $q.T); [System.Drawing.Graphics]::FromImage($b).CopyFromScreen($q.L, $q.T, 0, 0, $b.Size); $b.Save("$Dir\$name.png") }
  function At($x, $y) { $o = New-Object System.Drawing.Point 0, 0; [void][U]::ClientToScreen($h, [ref]$o); Go ($o.X + [int]($x * $k)) ($o.Y + [int]($y * $k)) }
  function Open($i) { At 28 (12 + 44 * $i + 20); Press 2 4; Rest 400 }
  $r = New-Object U+R; [void][U]::GetClientRect($h, [ref]$r); $wide = $r.Rt / $k
  Rest 2500; Word 'harboursample'
  # Right click on the sample. The lines are: End task, End with all, Priority, Rules, Efficiency mode, Half of the cores, Suspend...
  function Menu { At 300 (100 + 45); Press 8 16 }
  $script:look = 'rules-0-menu'; Menu; Choose 3, 1; Check 'the priority is changed' ((Class $idle) -eq 'BelowNormal'); Check 'without a rule' ((RulesNow) -eq '')
  Menu; Choose 3, 5; Check 'it is kept as a rule' ((RulesNow) -eq "p 1 0`tharboursample.exe`n"); Shoot 'rules-1-added'
  $busy = Start-Process $sample 'idle' -WindowStyle Hidden -PassThru; Check 'another one gets it by itself' (Until 7000 { (Class $busy) -eq 'BelowNormal' })
  Menu; $script:look = 'rules-2-priority'; Choose 3, 4; Check 'a new priority changes the rule' ((RulesNow) -eq "p 4 0`tharboursample.exe`n" -or (RulesNow) -match '^p 3 0'); (RulesNow).Trim()
  Menu; $script:look = 'rules-3-rules'; Choose 4, 1; Check 'to be told is a rule' ((RulesNow) -match "t 25 60`tharboursample.exe")
  Menu; Choose 6; Check 'half of the cores' ([int64]$idle.ProcessorAffinity -ne [int64](Get-Process -Id $PID).ProcessorAffinity)
  Menu; Choose 7; Check 'suspended' (Until 2000 { $idle.Refresh(); @($idle.Threads | Where-Object { $_.WaitReason -ne 'Suspended' }).Count -eq 0 }); Rest 1200; Shoot 'rules-4-suspended'
  Menu; Choose 7; Check 'and goes on' (Until 2000 { $idle.Refresh(); @($idle.Threads | Where-Object { $_.WaitReason -eq 'Suspended' }).Count -eq 0 })
  Rest 1200; $old_text = [System.Windows.Forms.Clipboard]::GetDataObject(); $had = [System.Windows.Forms.Clipboard]::ContainsText(); $text = if ($had) { [System.Windows.Forms.Clipboard]::GetText() }
  if (-not @($old_text.GetFormats() | Where-Object { $_ -notin "Text", "UnicodeText", "System.String", "Locale", "OEMText" }).Count) { Menu; Choose 9; Check 'the command line is copied' ([System.Windows.Forms.Clipboard]::GetText() -match 'harboursample\.exe"? +idle'); if ($had) { [System.Windows.Forms.Clipboard]::SetText($text) } else { [System.Windows.Forms.Clipboard]::Clear() } } else { 'the clipboard holds something else than text, so copying was not tried' }
  Tap 0x1B; Open 7; Shoot 'rules-5-page'; Check 'two rules' (((RulesNow) -split "`n").Count -eq 3)
  At 300 (100 + 15); Press 2 4; Rest 100; At ($wide - 74) 30; Press 2 4; Rest 700; Check 'the button deletes one' (((RulesNow) -split "`n").Count -eq 2)
  At 300 (100 + 15); Press 2 4; Tap 0x2E; Rest 700; Check 'Delete deletes the other' ((RulesNow) -eq ''); Check 'and the programs are as before' (Until 2000 { (Class $busy) -eq 'Normal' }); Shoot 'rules-6-none'
  Open 2; Word 'harbour '; Shoot 'rules-7-history'
  At ($wide - 74) 30; Press 2 4; Choose 3; Shoot 'rules-8-month'; Down 0x28; Up 0x28
  At 300 (100 + 15); Press 8 16; Choose 3; Rest 1500; Shoot 'rules-9-forgotten'
  Check 'forgetting reaches the file' (Until 4000 { -not ([IO.File]::ReadAllText("$work\home\history.txt") -match 'harbour photos') }); Check 'the others stay' ([IO.File]::ReadAllText("$work\home\history.txt") -match 'harbour letters')
  # A busy one, with a rule that does not take a minute.
  [void][U]::PostMessage($h, 0x10, $zero, $zero); Check 'it closes' (Until 2000 { (Get-Process -Id $tm.Id -ErrorAction SilentlyContinue) -eq $null })
  Stop-Process -Id $busy.Id; [IO.File]::WriteAllText($rulesFile, "t 4 5`tharboursample.exe`n"); Stop-Process -Id $p.Id; Rest 300; $p = Start-Process $Exe -PassThru; Rest 1500
  $busy = Start-Process $sample 'busy' -WindowStyle Hidden -PassThru; Go ($f.Left + 60) ($f.Top + 40)
  foreach ($i in 1..11) { Rest 1500; $q = Rect (Bar); $b = New-Object System.Drawing.Bitmap ($q.Rt - $q.L), ($q.B - $q.T); [System.Drawing.Graphics]::FromImage($b).CopyFromScreen($q.L, $q.T, 0, 0, $b.Size); $b.Save("$Dir\pill-$('{0:00}' -f $i).png") }
} finally {
  foreach ($v in 0x12, 0x11, 0x10) { [U]::keybd_event($v, 0, 2, $zero) }
  if (-not $p.HasExited) { Stop-Process -Id $p.Id }
  if ($tm -and -not $tm.HasExited) { Stop-Process -Id $tm.Id }
  $idle, $busy | Where-Object { $_ -and -not $_.HasExited } | Stop-Process
  Rest 300; Remove-Item "$work\home\history.txt", $sample -ErrorAction SilentlyContinue
  [System.Windows.Forms.Cursor]::Position = $old; $f.Close()
}
"$script:bad failed"

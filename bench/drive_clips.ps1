# Uses the clipboard list and quick search with real keys and clicks, with texts and pictures of its own.
param([string]$Exe, [string]$Dir, [int]$Apps)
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
# A bar that already runs gets Win+V instead, and everything that is copied here pushes the person's own entries out of its list.
if (-not [U]::RegisterHotKey($zero, 9, 1, 0x20)) { 'FAIL  a bar is running already, close it first'; return }; [void][U]::UnregisterHotKey($zero, 9)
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
$env:BLOODY_SMOOTH_HOME = Join-Path $env:TEMP 'bloody-smooth-drive-clips'
if (Test-Path $env:BLOODY_SMOOTH_HOME) { Remove-Item $env:BLOODY_SMOOTH_HOME -Recurse }
# What was on the clipboard comes back at the end, and what this script copied leaves the history of Windows again.
$C = [System.Windows.Forms.Clipboard]
$had = $null; $kind = ''
if ($C::ContainsFileDropList()) { $had = $C::GetFileDropList(); $kind = 'files' } elseif ($C::ContainsImage()) { $had = $C::GetImage(); $kind = 'image' } elseif ($C::ContainsText()) { $had = $C::GetText(); $kind = 'text' }
$box = New-Object System.Windows.Forms.TextBox
$box.Multiline = $true; $box.BackColor = [System.Drawing.Color]::FromArgb(40, 40, 60); $box.ForeColor = 'White'; $box.BorderStyle = 'FixedSingle'; $box.Bounds = New-Object System.Drawing.Rectangle 20, 20, 300, 90; $f.Controls.Add($box)
$f.Show(); $f.Activate(); Go ($f.Left + 100) ($f.Top + 60); Press 2 4; $box.Focus() | Out-Null
if (-not (Test-Path $Exe)) { "FAIL  $Exe is not there"; if ($f) { $f.Close() }; exit 1 }
# Set before the program starts, because it only reads its own copy: without it Windows would show a real permission prompt.
$env:BLOODY_SMOOTH_TEST_ADMIN = Join-Path $env:TEMP 'bloody-smooth-drive-clips-files\admin.txt'
$p = Start-Process $Exe -PassThru
function Bar { Mine $p.Id $none 'Bloody Smooth bar' $true }
function IsOpen { $q = Rect (Bar); ($q.B - $q.T) -gt 200 * $k }
function Keys($s) { if ([U]::GetForegroundWindow() -ne (Bar)) { Check "the panel has the keyboard before '$s'" $false; return }; [System.Windows.Forms.SendKeys]::SendWait($s); Rest 200 }
function Chord($a, $b) { [U]::keybd_event($a, 0, 0, $zero); Rest 30; [U]::keybd_event($b, 0, 0, $zero); Rest 30; [U]::keybd_event($b, 0, 2, $zero); Rest 30; [U]::keybd_event($a, 0, 2, $zero); Rest 350 }
function WinV { Chord 0x5B 0x56 }
function AltSpace { Chord 0x12 0x20 }
# A place on a panel that is W points wide.
function Hit($x, $y, $W) { $q = Rect (Bar); Go (($q.L + $q.Rt) / 2 - [int](($W / 2 - $x) * $k)) ($q.T + [int]($y * $k)); Press 2 4; Rest 200 }
function Back { [U]::GetForegroundWindow() -eq $f.Handle }
function Kept { $t = "$env:BLOODY_SMOOTH_HOME\clips.txt"; if (Test-Path $t) { Get-Content $t -Raw -Encoding UTF8 } else { '' } }
function Pictures { @(Get-ChildItem "$env:BLOODY_SMOOTH_HOME\clips" -Filter *.png -ErrorAction SilentlyContinue).Count }
$tools = Join-Path $env:TEMP 'bloody-smooth-drive-clips-files'; [void](New-Item -ItemType Directory -Force $tools)
'x' | Set-Content "$tools\Harbour plan.txt"; 'x' | Set-Content "$tools\Budget.txt"
$texts = 'Meet at the north entrance, 13:00', 'https://www.rust-lang.org/learn', '#2f7cf6', ("The harbour office opens at eight. Bring the blue folder and the two keys.`r`n`r`n" + 'The boat leaves from pier four, and the return trip starts at six in the evening.')
try {
  [void](Until 4000 { (Bar) -ne $zero }); Rest 1000
  foreach ($t in $texts) { $C::SetText($t); Rest 300 }
  $l = New-Object System.Collections.Specialized.StringCollection; [void]$l.Add("$tools\Harbour plan.txt"); [void]$l.Add("$tools\Budget.txt"); $C::SetFileDropList($l); Rest 300
  $b = New-Object System.Drawing.Bitmap 1200, 750; $g = [System.Drawing.Graphics]::FromImage($b)
  $g.FillRectangle((New-Object System.Drawing.Drawing2D.LinearGradientBrush (New-Object System.Drawing.Rectangle 0, 0, 1200, 750), ([System.Drawing.Color]::FromArgb(20, 40, 160)), ([System.Drawing.Color]::FromArgb(240, 120, 60)), 30), 0, 0, 1200, 750); $g.FillEllipse([System.Drawing.Brushes]::Gold, 700, 100, 300, 300)
  $C::SetImage($b); Check 'a copied picture becomes a file' (Until 4000 { (Pictures) -eq 2 }); Rest 200
  # What a program marks as private.
  $d = New-Object System.Windows.Forms.DataObject; $d.SetText('hidden-word'); $d.SetData('ExcludeClipboardContentFromMonitorProcessing', (New-Object IO.MemoryStream (,[byte[]](1, 0, 0, 0)))); $C::SetDataObject($d, $true); Rest 300
  $d = New-Object System.Windows.Forms.DataObject; $d.SetImage($b); $d.SetData('CanIncludeInClipboardHistory', (New-Object IO.MemoryStream (,[byte[]](0, 0, 0, 0)))); $C::SetDataObject($d, $true); Rest 900
  Check 'private pictures are left out' ((Pictures) -eq 2)
  Check 'the text box has the keyboard' (Back)
  WinV; Check 'Win+V opens the list' (IsOpen); Check 'and it has the keyboard' ([U]::GetForegroundWindow() -eq (Bar)); Rest 400; Shot 'clips-0-first'
  WinV; Check 'Win+V closes it again' (-not (IsOpen)); Check 'and the text box has the keyboard again' (Until 800 { Back })
  WinV; Keys 'north'; Shot 'clips-1-search'; Keys '{ENTER}'
  Check 'Enter pastes into the text box' (Until 1500 { $box.Text -eq $texts[0] })
  Rest 300; $box.Clear(); WinV; Keys 'hidden'; Shot 'clips-2-nothing'; Keys '{ENTER}'; Rest 300; Check 'private texts are left out' ($box.Text -eq ''); Keys '{ESC}'; Keys '{ESC}'; Check 'Escape twice closes it' (Until 800 { -not (IsOpen) })
  WinV; Keys 'rust'; Shot 'clips-3-link'; Keys '^{ENTER}'; Rest 500; Check 'Ctrl+Enter only copies' ($C::GetText() -eq $texts[1] -and $box.Text -eq '' -and -not (IsOpen))
  WinV; Keys 'north'; Keys '^p'; Check 'Ctrl+P keeps it on the disk' ((Kept) -match 'Meet at the north'); Check 'only that one' (-not ((Kept) -match 'rust|2f7'))
  Keys '^{BACKSPACE}'; Rest 200; Shot 'clips-4-kept'
  Keys '{TAB}'; Rest 500; Shot 'clips-5-pictures'; Keys '{ENTER}'; Rest 700
  Check 'a picture comes back whole' ($C::ContainsImage() -and $C::GetImage().Width -eq 1200 -and $C::GetImage().Height -eq 750); Check 'and is not kept twice' ((Pictures) -eq 2)
  $box.Clear(); WinV; Hit 890 43 880; if (-not (IsOpen)) { WinV }; Hit 820 43 880; Rest 200; Shot 'clips-6-files'; Hit 392 142 880; Rest 300
  Check 'files are copied by the button' ($C::ContainsFileDropList() -and $C::GetFileDropList().Count -eq 2)
  WinV; Keys 'harbour office'; Shot 'clips-7-text'; Hit 601 (620 - 88) 880; Check 'the big button pastes' (Until 1500 { $box.Text -eq $texts[3] })
  $box.Clear(); WinV; Keys '2f7'; Shot 'clips-8-colour'; Keys '{DELETE}'; Keys '{ENTER}'; Rest 200; Check 'Delete removes it' ($box.Text -eq ''); Keys '{ESC}'
  Hit 44 43 880; Shot 'clips-9-sure'; Check 'one press on the bin empties nothing' ((Pictures) -eq 2); Hit 44 43 880; Rest 200; Shot 'clips-10-empty'
  Check 'the second one does' ((Pictures) -eq 0); Check 'the kept one stays' ((Kept) -match 'Meet at the north'); Go ($f.Left + 60) ($f.Top + 90); Press 2 4; Check 'a click elsewhere closes it' (Until 1000 { -not (IsOpen) })
  $box.Focus() | Out-Null
  AltSpace; Check 'Alt+Space opens the search' ([U]::GetForegroundWindow() -eq (Bar)); Shot 'seek-0-empty'
  Keys 'no'; Rest 1200; Shot 'seek-1-no'; Check 'it shows answers' (IsOpen); Keys '{DOWN}'; Keys '{DOWN}'; Shot 'seek-2-down'
  Keys '^{BACKSPACE}'; Keys '12*12'; Shot 'seek-3-sum'; Keys '{ENTER}'; Rest 200; Check 'Enter takes the result of a sum' ($C::GetText() -eq '144'); Check 'and gives the keyboard back' (Until 800 { Back })
  $had = @(Get-Process charmap -ErrorAction SilentlyContinue).Count
  AltSpace; Keys 'character map'; Rest 500; Keys '^{ENTER}'; Check 'Ctrl+Enter asks for a program as administrator' ((Until 3000 { Test-Path "$tools\admin.txt" }) -and @(Get-Content "$tools\admin.txt").Count -eq 1 -and "$(Get-Content "$tools\admin.txt")" -like "runas`t*" -and @(Get-Process charmap -ErrorAction SilentlyContinue).Count -eq $had); Check 'and the search is closed' (Until 800 { -not (IsOpen) }); $box.Focus() | Out-Null; $f.Activate(); Rest 300
  AltSpace; Keys 'blue'; Rest 300; Shot 'seek-4-settings'; Keys '{ESC}'; Keys '{ESC}'; Check 'Escape twice closes the search' (Until 800 { Back })
  AltSpace; AltSpace; Check 'Alt+Space closes it again' (Until 800 { Back })
  AltSpace; WinV; Check 'Win+V takes the place of the search' (IsOpen); Shot 'clips-11-after'; Keys '{ESC}'; Check 'and still gives the keyboard back' (Until 800 { Back })
  $x = Get-Process -Id $p.Id; "after use: private $([math]::Round($x.PrivateMemorySize64/1MB,1)) MB, handles $($x.HandleCount)"
  Stop-Process -Id $p.Id; Rest 400; $p = Start-Process $Exe -PassThru; [void](Until 4000 { (Bar) -ne $zero }); Rest 1000
  WinV; Shot 'clips-12-again'; Keys '{ENTER}'; Check 'the kept one outlasts a restart' (Until 1500 { $box.Text -eq $texts[0] })
  Check 'Alt+Space is taken while the bar runs' (-not [U]::RegisterHotKey($zero, 9, 1, 0x20))
  Stop-Process -Id $p.Id; Rest 400
  $free = [U]::RegisterHotKey($zero, 9, 1, 0x20); if ($free) { [void][U]::UnregisterHotKey($zero, 9) }; Check 'Alt+Space is free again afterwards' $free
} finally {
  if (-not $p.HasExited) { Stop-Process -Id $p.Id }
  foreach ($v in 0x5B, 0x12, 0x11) { if ([System.Windows.Forms.Control]::ModifierKeys -ne 'None') { [U]::keybd_event($v, 0, 2, $zero) } }
  Rest 200
  & "$PSScriptRoot\history_clean.ps1"
  if ($kind -eq 'text') { $C::SetText($had) } elseif ($kind -eq 'files') { $C::SetFileDropList($had) } elseif ($kind -eq 'image') { $C::SetImage($had) } else { $C::Clear() }
  Remove-Item $tools -Recurse
  [System.Windows.Forms.Cursor]::Position = $old; $f.Close()
}
"$script:bad failed"

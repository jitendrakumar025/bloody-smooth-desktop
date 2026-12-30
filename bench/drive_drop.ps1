# Drags two files of its own onto the pill, looks at the panel, and drags them out again onto its backdrop.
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
Add-Type @'
using System; using System.Threading; using System.Runtime.InteropServices;
public class M {
  [DllImport("user32")] static extern bool SetCursorPos(int x, int y);
  [DllImport("user32")] static extern bool SetProcessDpiAwarenessContext(IntPtr v);
  [DllImport("user32")] static extern IntPtr SetThreadDpiAwarenessContext(IntPtr v);
  [DllImport("user32")] static extern void mouse_event(uint f, int x, int y, int d, IntPtr e);
  // Moves on a thread of its own, because dragging keeps the script waiting.
  public static void Run(int[] p, int last) { new Thread(delegate() { SetThreadDpiAwarenessContext((IntPtr)(-4)); Thread.Sleep(250);
    for (int i = 0; i < p.Length; i += 3) { SetCursorPos(p[i], p[i + 1]); mouse_event(1, 1, 0, 0, IntPtr.Zero); Thread.Sleep(p[i + 2]); }
    Thread.Sleep(last); mouse_event(4, 0, 0, 0, IntPtr.Zero); }) { IsBackground = true }.Start(); }
}
'@
$env:BLOODY_SMOOTH_HOME = Join-Path $env:TEMP 'bloody-smooth-drive-quick'
$clip = [System.Windows.Forms.Clipboard]::GetText()
$box = Join-Path $env:TEMP 'bloody-smooth-drop'; [void](New-Item -ItemType Directory -Force $box); $mine = @("$box\holiday plan.txt", "$box\budget.txt"); $mine | ForEach-Object { Set-Content $_ 'test' }
$script:arm = $false; $script:got = @(); $script:shot = $null
$f.AllowDrop = $true
$f.add_MouseDown({ if ($script:arm) { $script:arm = $false; $d = New-Object System.Windows.Forms.DataObject; $c = New-Object System.Collections.Specialized.StringCollection; $c.AddRange($mine); $d.SetFileDropList($c); $script:effect = $f.DoDragDrop($d, 'Copy, Link') } })
$script:over = 0
$f.add_DragOver({ param($s, $e) $script:over++; $script:may = "$($e.AllowedEffect) $($e.Data.GetFormats() -join ',')"; $e.Effect = 'Copy' })
$f.add_DragDrop({ param($s, $e) $script:drops++; $script:got = @($e.Data.GetData('FileDrop')) })
$f.add_DragLeave({ $script:left++ })
$f.Show(); if (-not (Test-Path $Exe)) { "FAIL  $Exe is not there"; if ($f) { $f.Close() }; exit 1 }
$p = Start-Process $Exe -PassThru
function Bar { Mine $p.Id $none 'Bloody Smooth bar' $true }
function Keys($s) { if ([U]::GetForegroundWindow() -ne (Bar)) { Check "the bar has the keyboard before '$s'" $false; return }; [System.Windows.Forms.SendKeys]::SendWait($s); Rest 250 }
function IsOpen { $q = Rect (Bar); ($q.B - $q.T) -gt 300 }
function Open-Home { $q = Rect (Bar); Go ($q.Rt - [int]((52 + 42 * $Apps + 8 + 60) * $k)) ($q.T + [int](23 * $k)); Press 2 4; [void](Until 1500 { IsOpen }); Rest 300 }
function Hit($x, $y) { $q = Rect (Bar); Go ($q.Rt - [int]((456 - $x) * $k)) ($q.T + [int]($y * $k)); Press 2 4; Rest 200 }
function Kept { $t = "$env:BLOODY_SMOOTH_HOME\home.txt"; if (Test-Path $t) { Get-Content $t -Raw } else { '' } }
try {
  [void](Until 4000 { (Bar) -ne $zero }); Rest 1200
  $q = Rect (Bar); $px = $q.Rt - [int]((52 + 42 * $Apps + 8 + 60) * $k); $py = $q.T + [int](23 * $k)
  $timer = New-Object System.Windows.Forms.Timer; $timer.Interval = 1900; $timer.add_Tick({ $timer.Stop(); Shot 'drop-0-over' })
  $script:arm = $true; Go 400 400; [M]::Run(@(420, 420, 60, 600, 700, 60, ($px - 40), ($py - 60), 60, $px, $py, 200, $px, ($py + 3), 300, ($px + 6), ($py - 300), 200, ($px + 8), ($py - 302), 900), 100)
  $timer.Start(); [U]::mouse_event(2, 0, 0, 0, $zero); Rest 4200
  Check 'files over the pill open the panel, and it stays' (IsOpen); Check 'the panel takes a copy' ("$script:effect" -eq 'Copy'); Shot 'drop-1-kept'
  Check 'the files are still where they were' ((Test-Path $mine[0]) -and (Test-Path $mine[1]))
  $q = Rect (Bar); $lx = $q.Rt - [int](306 * $k); # With music playing there is a player above the list.
  $line = if (($q.B - $q.T) / $k -gt 610) { 288 } else { 204 }; $ly = $q.T + [int]($line * $k)
  $script:over = 0; $script:left = 0; $script:drops = 0; $script:may = ''
  Go $lx $ly; [U]::mouse_event(2, 0, 0, 0, $zero); Rest 100; [M]::Run(@(($lx - 10), $ly, 60, ($lx - 60), ($ly - 20), 60, 600, 400, 150, 420, 380, 300, 422, 382, 200), 100); 1..14 | ForEach-Object { Rest 80; $c = [System.Windows.Forms.Cursor]::Position; $script:way += " $($c.X),$($c.Y)$(if (IsOpen) { 'o' })" }; Rest 1300
  if (-not $script:got.Count) { "over the backdrop $script:over times, left $script:left, dropped $script:drops, $script:may; way$script:way" }
  Check "they can be dragged out again ($($script:got.Count) files)" (($script:got -join '|') -eq ($mine -join '|'))
  Check 'and the panel is closed then' (-not (IsOpen)); Check 'nothing was moved' ((Test-Path $mine[0]) -and (Test-Path $mine[1]))
  Open-Home; Hit 150 $line; Rest 200; Check 'a click copies the files' (@([System.Windows.Forms.Clipboard]::GetFileDropList()).Count -eq 2)
  $script:arm = $true; Go 400 400; [M]::Run(@(420, 420, 60, $px, ($py - 60), 60, $px, $py, 400, 500, 500, 200, 502, 502, 200), 0); [U]::mouse_event(2, 0, 0, 0, $zero); Rest 2500; Shot 'drop-2-left'
  Check 'leaving with the files closes the panel again' (-not (IsOpen))
} finally {
  [U]::mouse_event(4, 0, 0, 0, $zero); Remove-Item -Recurse $box
  if ($clip) { [System.Windows.Forms.Clipboard]::SetText($clip) }
  if (-not $p.HasExited) { Stop-Process -Id $p.Id }
  [System.Windows.Forms.Cursor]::Position = $old; $f.Close()
}
"$script:bad failed"

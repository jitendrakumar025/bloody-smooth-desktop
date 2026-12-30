# Opens the panels of Windows from the bar and turns the volume up and down one step.
# Puts the pointer back afterwards.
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
$f.Bounds = New-Object System.Drawing.Rectangle $wa.Left, ($wa.Bottom - 380), $wa.Width, 380
$f.add_Paint({ param($s, $e) $b = New-Object System.Drawing.Drawing2D.LinearGradientBrush $s.ClientRectangle, ([System.Drawing.Color]::FromArgb(34, 60, 110)), ([System.Drawing.Color]::FromArgb(170, 70, 120)), 0; $e.Graphics.FillRectangle($b, $s.ClientRectangle); $e.Graphics.DrawString('Test window of Bloody Smooth. It closes by itself.', $s.Font, [System.Drawing.Brushes]::White, 20, 124) })
$old = [System.Windows.Forms.Cursor]::Position
$env:BLOODY_SMOOTH_HOME = Join-Path $env:TEMP 'bloody-smooth-drive'
$f.Show(); if (-not (Test-Path $Exe)) { "FAIL  $Exe is not there"; if ($f) { $f.Close() }; exit 1 }
$p = Start-Process $Exe -PassThru
function Front { $o = 0; [void][U]::GetWindowThreadProcessId([U]::GetForegroundWindow(), [ref]$o); (Get-Process -Id $o).ProcessName }
# The hidden taskbar of Windows comes up with its panels and lies over the bar for a while. Never click on that.
function Free($x) { Until 5000 { $o = 0; [void][U]::GetWindowThreadProcessId([U]::WindowFromPoint((New-Object System.Drawing.Point $x, $y)), [ref]$o); $o -eq $p.Id } }
function Esc { [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Rest 700 }
try {
  [void](Until 4000 { (Mine $p.Id $none 'Bloody Smooth bar' $true) -ne $zero }); Rest 1000
  $r = Rect (Mine $p.Id $none 'Bloody Smooth bar' $true); $y = $r.T + [int](23 * $k)
  $end = $r.Rt - [int]((25 + 42 * $Apps + 27) * $k)
  foreach ($x in @(@('date', ($end - [int](200 * $k))), @('network', ($end - [int](390 * $k))))) {
    Go ($r.L + 50) ($r.T - 200); Press 2 4; if (-not (Free $x[1])) { Check "$($x[0]): the bar is free again" $false; continue }
    $was = Front; Go $x[1] $y; Press 2 4; [void](Until 2500 { (Front) -ne $was }); Rest 300
    $now = Front; Check "$($x[0]) opens a panel of Windows ($now)" ($now -ne $was); if ($now -ne $was) { Esc }
  }
  Go ($r.L + 50) ($r.T - 200); Press 2 4; if (-not (Free ($end - [int](390 * $k)))) { 'the bar stayed covered'; return }
  Go ($end - [int](390 * $k)) $y; Rest 200
  [U]::mouse_event(0x800, 0, 0, 120, $zero); Rest 500; Shot 'bar-7-volume'; [U]::mouse_event(0x800, 0, 0, -120, $zero); Rest 300
} finally {
  if (-not $p.HasExited) { Stop-Process -Id $p.Id }
  [System.Windows.Forms.Cursor]::Position = $old; $f.Close()
}
"$script:bad failed"

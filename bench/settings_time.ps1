# Times how long the settings take to open and the theme to change, in ours and in the Rust version.
param([string]$Exe, [string]$Dir, [int]$Apps, [ValidateSet("Blood", "Rust")][string]$Who, [int]$Rounds = 8)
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
$f.Bounds = New-Object System.Drawing.Rectangle $wa.Left, ($wa.Top + 60), $wa.Width, ($wa.Height - 60)
$f.add_Paint({ param($s, $e) $b = New-Object System.Drawing.Drawing2D.LinearGradientBrush $s.ClientRectangle, ([System.Drawing.Color]::FromArgb(34, 60, 110)), ([System.Drawing.Color]::FromArgb(170, 70, 120)), 0; $e.Graphics.FillRectangle($b, $s.ClientRectangle); $e.Graphics.DrawString('Test window of Bloody Smooth. It closes by itself.', $s.Font, [System.Drawing.Brushes]::White, 20, 124) })
$old = [System.Windows.Forms.Cursor]::Position
$r0 = Split-Path $PSScriptRoot; $orig = "$r0\.tools\original\smooth-desktop.exe"
$env:SMOOTH_HOME = "$r0\.tools\original\home"; $env:SMOOTH_TEST = '1'; $env:BLOODY_SMOOTH_HOME = Join-Path $env:TEMP 'bloody-smooth-settings-time'
if (Test-Path $env:BLOODY_SMOOTH_HOME) { Remove-Item $env:BLOODY_SMOOTH_HOME -Recurse }
$one = New-Object System.Drawing.Bitmap 1, 1; $g1 = [System.Drawing.Graphics]::FromImage($one)
function At($x, $y) { $g1.CopyFromScreen([int]$x, [int]$y, 0, 0, $one.Size); $one.GetPixel(0, 0) }
# Milliseconds from an action until a point on the screen looks different.
function Time($x, $y, $act) {
  $a = At $x $y; $w = [Diagnostics.Stopwatch]::StartNew(); & $act
  while ($w.ElapsedMilliseconds -lt 3000) { $b = At $x $y; if ([Math]::Abs($a.R - $b.R) + [Math]::Abs($a.G - $b.G) + [Math]::Abs($a.B - $b.B) -gt 24) { return $w.Elapsed.TotalMilliseconds } }
  throw 'nothing changed'
}
function Middle($v) { $s = @($v | Sort-Object); '{0:N0} ms (of {1}: {2:N0} to {3:N0})' -f $s[[int][Math]::Floor($s.Count / 2)], $s.Count, $s[0], $s[-1] }
$f.Show(); $f.Activate(); $rust = $Who -eq 'Rust'
$p = if ($rust) { Start-Process $orig -ArgumentList '--try' -WorkingDirectory (Split-Path $orig) -PassThru } else { Start-Process $Exe -PassThru }
try {
  Rest 5000; $opened = @(); $turned = @()
  if (-not $rust) { $h = Mine $p.Id $none 'Bloody Smooth bar' $true; $q = Rect $h; $mx = $q.L + 60; $my = $q.B - 34; $c = ($q.L + $q.Rt) / 2; }
  else { $mx = 119; $my = 1039 }
  for ($i = 0; $i -lt $Rounds; $i++) {
    Go $mx $my; Press 8 16; Rest 700
    if ($rust) { Go 115 294; $opened += Time 960 800 { [U]::mouse_event(2, 0, 0, 0, $zero); [U]::mouse_event(4, 0, 0, 0, $zero) } }
    else { [U]::keybd_event(0x28, 0, 0, $zero); [U]::keybd_event(0x28, 0, 2, $zero); Rest 100; $opened += Time 960 800 { [U]::keybd_event(13, 0, 0, $zero); [U]::keybd_event(13, 0, 2, $zero) } }
    Rest 700
    if ($i -eq 0) { Shot "time-$Who" }
    if ($rust) { Go 430 247; Press 2 4; Rest 700; $dark = 1183, 248; $light = 1337, 248 }
    else { $q = Rect $h; Go ($c - 340 * $k) ($q.T + 124 * $k); Press 2 4; Rest 400; $y = $q.T + 118 * $k; $dark = ($c + 148 * $k), $y; $light = ($c + 252 * $k), $y }
    Go $dark[0] $dark[1]; Press 2 4; Rest 700; Go $light[0] $light[1]
    $turned += Time 960 900 { [U]::mouse_event(2, 0, 0, 0, $zero); [U]::mouse_event(4, 0, 0, 0, $zero) }; Rest 600
    if ($i -eq 0) { Shot "time-$Who-light" }
    Go $dark[0] $dark[1]; Press 2 4; Rest 500
    if ($rust) { Go 1493 248; Press 2 4; Rest 400 }
    Go 1556 113; if (-not $rust) { Go ($c + 408 * $k) ($q.T + 35 * $k) }; Press 2 4; Rest 700
  }
  "$Who settings open: $(Middle $opened)"; "$Who theme to light: $(Middle $turned)"
} finally {
  if ($rust) { Start-Process $orig -ArgumentList '--quit' -Wait } elseif (-not $p.HasExited) { Stop-Process -Id $p.Id }
  [System.Windows.Forms.Cursor]::Position = $old; $f.Close()
}

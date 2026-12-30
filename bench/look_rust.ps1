# Opens the settings of the Rust version in its trial mode and looks at every page. Changes nothing in them.
param([string]$Exe, [string]$Dir, [int]$Apps, [string]$Where = "")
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
$Spots = @($Where -split ';' | Where-Object { $_ })
$r0 = Split-Path $PSScriptRoot; $orig = "$r0\.tools\original\smooth-desktop.exe"
$env:SMOOTH_HOME = "$r0\.tools\original\home"; $env:SMOOTH_TEST = '1'
$f.Show(); $f.Activate()
$p = Start-Process $orig -ArgumentList '--try' -WorkingDirectory (Split-Path $orig) -PassThru
try {
  Rest 5000
  $all = @(Get-Process smooth-desktop | ForEach-Object Id); $h = $zero; $bar = $null
  while (($h = [U]::FindWindowEx($zero, $h, $none, $none)) -ne $zero) { $o = 0; [void][U]::GetWindowThreadProcessId($h, [ref]$o); if ($all -contains $o -and [U]::IsWindowVisible($h)) { $q = Rect $h; "window $($q.L),$($q.T) $($q.Rt - $q.L)x$($q.B - $q.T)"; if ($q.B - $q.T -gt 50 -and $q.B - $q.T -lt 140 -and $q.Rt - $q.L -gt 900) { $bar = $q } } }
  Shot 'rust-0'
  if ($bar) { Go ($bar.L + 60) ([int](($bar.T + $bar.B) / 2)); Press 8 16; Rest 900; Go 115 294; Press 2 4; Rest 1500; Shot 'rust-2-settings'
    foreach ($s in $Spots) { $a = $s -split ','; Go ([int]$a[0]) ([int]$a[1]); if ($a[2] -eq 'c') { Press 2 4; Rest 700 } else { for ($i = 0; $i -lt [int]$a[2]; $i++) { [U]::mouse_event(0x800, 0, 0, -120, $zero); Rest 60 }; Rest 700 }; Shot "rust-$($a[3])" } }
} finally { Start-Process $orig -ArgumentList '--quit' -Wait; [System.Windows.Forms.Cursor]::Position = $old; $f.Close() }

# Uses the quick settings as a person would. It changes volume (only down), brightness and power mode for a moment and puts
# them back. It never touches Wi-Fi, Bluetooth, the sound output or the theme. Pictures show network names: delete them.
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
using System; using System.Runtime.InteropServices;
public class V {
  [ComImport, Guid("BCDE0395-E52F-467C-8E3D-C4579291692E")] class E {}
  [Guid("A95664D2-9614-4F35-A746-DE8DB63617E6"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)] interface IE { int a(); int GetDefaultAudioEndpoint(int f, int r, out ID d); }
  [Guid("D666063F-1587-4E43-81F1-B948E807363F"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)] interface ID { int Activate(ref Guid g, int c, IntPtr p, [MarshalAs(UnmanagedType.IUnknown)] out object o); }
  [Guid("5CDF2C82-841E-4546-9722-0CF74078229A"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)] interface IV { int a(); int b(); int c(); int d(); int SetMasterVolumeLevelScalar(float v, IntPtr c); int e(); int GetMasterVolumeLevelScalar(out float v); }
  static IV Get() { ID d; ((IE)new E()).GetDefaultAudioEndpoint(0, 1, out d); Guid g = typeof(IV).GUID; object o; d.Activate(ref g, 23, IntPtr.Zero, out o); return (IV)o; }
  public static float Read() { float v; Get().GetMasterVolumeLevelScalar(out v); return v; }
  public static void Write(float v) { Get().SetMasterVolumeLevelScalar(v, IntPtr.Zero); }
  [DllImport("powrprof")] static extern int PowerGetEffectiveOverlayScheme(out Guid g);
  [DllImport("powrprof")] static extern int PowerSetActiveOverlayScheme(ref Guid g);
  public static Guid Mode() { Guid g; PowerGetEffectiveOverlayScheme(out g); return g; }
  public static void SetMode(Guid g) { PowerSetActiveOverlayScheme(ref g); }
}
'@
function Light { (Get-CimInstance -Namespace root/wmi WmiMonitorBrightness).CurrentBrightness }
$vol = [V]::Read(); $mode = [V]::Mode(); $light = Light
$env:BLOODY_SMOOTH_HOME = Join-Path $env:TEMP 'bloody-smooth-drive-quick'
$clip = [System.Windows.Forms.Clipboard]::GetText()
# The backdrop is the same from top to bottom, so what differs from it in a row of pixels is ours. Returns left and width of each part.
function Row($y) { $b = New-Object System.Drawing.Bitmap $f.Width, 1; [System.Drawing.Graphics]::FromImage($b).CopyFromScreen($f.Left, $y, 0, 0, $b.Size); 0..($f.Width - 1) | ForEach-Object { $c = $b.GetPixel($_, 0); $c.R + $c.G + $c.B } }
function Parts($y) { $n = Row $y; $from = -1; for ($i = 0; $i -lt $n.Count; $i++) { $on = [math]::Abs($n[$i] - $plain[$i]) -gt 24; if ($on -and $from -lt 0) { $from = $i }; if (-not $on -and $from -ge 0) { if ($i - $from -gt 60) { , @(($f.Left + $from), ($i - $from)) }; $from = -1 } } }
$f.Show(); Rest 500; $plain = Row ($wa.Bottom - 300); if (-not (Test-Path $Exe)) { "FAIL  $Exe is not there"; if ($f) { $f.Close() }; exit 1 }
$p = Start-Process $Exe -PassThru
function Bar { Mine $p.Id $none 'Bloody Smooth bar' $true }
function Keys($s) { if ([U]::GetForegroundWindow() -ne (Bar)) { Check "the bar has the keyboard before '$s'" $false; return }; [System.Windows.Forms.SendKeys]::SendWait($s); Rest 250 }
function IsOpen { $q = Rect (Bar); ($q.B - $q.T) -gt 300 }
try {
  [void](Until 4000 { (Bar) -ne $zero }); Rest 1200
  $q = Rect (Bar)
  # The status island begins 3 islands from the left; its first signs are for the network and the sound.
  Shot 'quick-0-bar'; $row = @(Parts ($q.T + [int](6 * $k))); "parts of the bar: $(($row | ForEach-Object { $_ -join '+' }) -join ' ')"; $x = $row[$row.Count - 3][0] + 40
  Go $x ($q.T + [int](23 * $k)); Press 2 4; Check 'the status island opens the panel' (Until 1500 { IsOpen }); Rest 300
  Check 'it has the keyboard' ([U]::GetForegroundWindow() -eq (Bar)); Shot 'quick-1-soon'; Rest 3000; Shot 'quick-2-main'
  $q = Rect (Bar); $pl = @(Parts ($q.T + [int](200 * $k)))[0][0]; "panel at $pl"
  function At($px, $py) { Go ($pl + [int]($px * $k)) ($q.T + [int]($py * $k)) }
  function Hit($px, $py) { At $px $py; Press 2 4; Rest 250 }
  $low = [math]::Max([int]($vol * 100) - 12, 3)
  At (15 + 308 * $vol) 226; [U]::mouse_event(2, 0, 0, 0, $zero); Rest 50; At (15 + 308 * ($vol - 0.05)) 226; At (15 + 3.08 * $low + 1) 226; [U]::mouse_event(4, 0, 0, 0, $zero); Rest 200
  Check "dragging sets the volume ($([int]([V]::Read() * 100)) for $low)" ([math]::Abs([V]::Read() * 100 - $low) -le 1.5); [V]::Write($vol)
  Hit (15 + 352 * 0.5) 178; Rest 900; $now = Light; Check "a click sets the brightness ($now for 50)" ([math]::Abs($now - 50) -le 1)
  Hit (15 + 3.52 * $light + 1) 178; Rest 600
  Hit 330 116; Rest 200; Shot 'quick-3-power'; Hit 100 80; Check 'a click chooses the power mode' ([V]::Mode().ToString().StartsWith('961cc777')); Hit 29 30; [V]::SetMode($mode)
  Hit 150 46; Rest 3500; Shot 'quick-4-wifi'; Hit 29 30; Hit 330 46; Shot 'quick-5-bluetooth'; Hit 29 30; Hit 349 226; Shot 'quick-6-sound'
  Keys '{ESC}'; Check 'Escape goes back first' (IsOpen); Shot 'quick-7-back'
  Keys '{ESC}'; Check 'and closes then' (Until 1000 { -not (IsOpen) })
  $q = Rect (Bar); $row = @(Parts ($q.T + [int](6 * $k))); $x = $row[$row.Count - 3][0] + 40; Go $x ($q.T + [int](23 * $k)); Press 2 4; [void](Until 1500 { IsOpen }); Rest 1500; $q = Rect (Bar); $pl = @(Parts ($q.T + [int](200 * $k)))[0][0]
  Hit 56 362; Rest 500; Go 500 400; Rest 200; Shot 'quick-8-pick'; Press 2 4; Rest 300
  $c = [System.Windows.Forms.Clipboard]::GetText(); $b = New-Object System.Drawing.Bitmap 1, 1; [System.Drawing.Graphics]::FromImage($b).CopyFromScreen(501, 400, 0, 0, $b.Size); $o = $b.GetPixel(0, 0)
  Check "the picker copies the colour ($c)" ($c -eq ('#{0:X2}{1:X2}{2:X2}' -f $o.R, $o.G, $o.B)); Shot 'quick-9-copied'
  $x = Get-Process -Id $p.Id; "after use: private $([math]::Round($x.PrivateMemorySize64/1MB,1)) MB"
} finally {
  [V]::Write($vol); [V]::SetMode($mode); $b0 = Get-CimInstance -Namespace root/wmi WmiMonitorBrightnessMethods; [void](Invoke-CimMethod -InputObject $b0 -MethodName WmiSetBrightness -Arguments @{ Timeout = [uint32]0; Brightness = [byte]$light })
  if ($clip) { [System.Windows.Forms.Clipboard]::SetText($clip) }
  if (-not $p.HasExited) { Stop-Process -Id $p.Id }
  [System.Windows.Forms.Cursor]::Position = $old; $f.Close()
}
"$script:bad failed"

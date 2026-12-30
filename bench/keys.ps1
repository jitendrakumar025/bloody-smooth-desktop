# Times how fast the clipboard list (Win+V) or with -Search quick search (Alt+Space, for Windows Win+S) opens after the
# key press, and reads its memory: -Who Rust, Blood or Windows. Over a plain backdrop. It takes no pictures to disk.
param([ValidateSet('Rust', 'Blood', 'Windows')][string]$Who, [string]$Exe, [int]$Rounds = 7, [switch]$Search)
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
Add-Type @'
using System; using System.Collections.Generic; using System.Diagnostics; using System.Runtime.InteropServices;
public class T {
  [DllImport("user32")] static extern IntPtr GetDC(IntPtr h);
  [DllImport("gdi32")] static extern IntPtr CreateCompatibleDC(IntPtr d);
  [DllImport("gdi32")] static extern IntPtr SelectObject(IntPtr d, IntPtr o);
  [DllImport("gdi32")] static extern bool BitBlt(IntPtr d, int x, int y, int w, int h, IntPtr s, int sx, int sy, uint op);
  [DllImport("user32")] static extern void mouse_event(uint f, int x, int y, int d, IntPtr e);
  [DllImport("user32")] static extern void keybd_event(byte v, byte s, uint f, IntPtr e);
  [StructLayout(LayoutKind.Sequential)] struct BMI { public int Size, W, H; public short Planes, Bits; public int C, S, X, Y, U, I, P; }
  [DllImport("gdi32")] static extern IntPtr CreateDIBSection(IntPtr d, ref BMI b, uint u, out IntPtr p, IntPtr s, uint o);
  public static byte Key = 0x56, With = 0x5B;
  static IntPtr scr, mem, bits; static int W, H; static int[] row;
  static double Differs(int[] a, int[] b) { int d = 0; for (int i = 0; i < a.Length; i++) for (int s = 0; s < 24; s += 8) if (Math.Abs((a[i] >> s & 255) - (b[i] >> s & 255)) > 12) { d++; break; } return (double)d / a.Length; }
  public static void Ready(int w, int h) { W = w; H = h; row = new int[w * h]; scr = GetDC(IntPtr.Zero); mem = CreateCompatibleDC(scr); BMI b = new BMI(); b.Size = 40; b.W = w; b.H = -h; b.Planes = 1; b.Bits = 32; SelectObject(mem, CreateDIBSection(scr, ref b, 0, out bits, IntPtr.Zero, 0)); }
  static int[] Look(int x, int y) { BitBlt(mem, 0, 0, W, H, scr, x, y, 0x00CC0020); Marshal.Copy(bits, row, 0, W * H); int[] s = new int[(W / 3) * (H / 3)]; int n = 0; for (int j = 0; j < H / 3; j++) for (int i = 0; i < W / 3; i++) s[n++] = row[j * 3 * W + i * 3]; return s; }
  // Lets go of the mouse button, or presses the Windows key, and watches a part of the screen.
  public static double[] Open(bool key, int x, int y, int ms) {
    List<int[]> f = new List<int[]>(); List<double> t = new List<double>();
    f.Add(Look(x, y)); t.Add(0);
    if (!key) { mouse_event(2, 0, 0, 0, IntPtr.Zero); }
    Stopwatch sw = Stopwatch.StartNew();
    if (key) { keybd_event(With, 0, 0, IntPtr.Zero); keybd_event(Key, 0, 0, IntPtr.Zero); keybd_event(Key, 0, 2, IntPtr.Zero); keybd_event(With, 0, 2, IntPtr.Zero); } else mouse_event(4, 0, 0, 0, IntPtr.Zero);
    while (sw.ElapsedMilliseconds < ms) { double at = sw.Elapsed.TotalMilliseconds; f.Add(Look(x, y)); t.Add(at); }
    int k = 0; while (k < f.Count - 1 && Differs(f[k], f[0]) < 0.01) k++;
    int e = f.Count - 1; while (e > 0 && Differs(f[e - 1], f[f.Count - 1]) <= 0.01) e--;
    return new double[] { t[k], t[e], f.Count, Differs(f[0], f[f.Count - 1]) };
  }
}
'@
function Median($v) { $s = @($v | Sort-Object); $n = $s.Count; if ($n % 2) { $s[($n - 1) / 2] } else { ($s[$n / 2 - 1] + $s[$n / 2]) / 2 } }
function Mem($ids) { $a = 0; $r = 0; foreach ($i in $ids) { $m = Get-CimInstance Win32_PerfRawData_PerfProc_Process -Filter "IDProcess=$i"; $a += $m.PrivateBytes; $r += $m.WorkingSetPrivate }; "{0:0.0} MB, in RAM {1:0.0} MB" -f ($a / 1MB), ($r / 1MB) }
$old = [System.Windows.Forms.Cursor]::Position
$r0 = Split-Path $PSScriptRoot; $orig = "$r0\.tools\original\smooth-desktop.exe"
$env:SMOOTH_HOME = "$r0\.tools\original\home"; $env:SMOOTH_TEST = '1'; $env:BLOODY_SMOOTH_HOME = Join-Path $env:TEMP 'bloody-smooth-time-keys'
$f.Show(); Rest 200; if ($Who -eq "Windows" -and -not $Search) { [T]::Ready(1800, 840); $far = 60 } else { [T]::Ready(600, 420); $far = 660 }
if ($Who -eq 'Rust') { $p = Start-Process $orig -ArgumentList '--try' -WorkingDirectory (Split-Path $orig) -PassThru } elseif ($Who -eq 'Blood') { $p = Start-Process $Exe -PassThru }
function Ids { if ($Who -eq 'Rust') { @(Get-Process smooth-desktop | ForEach-Object Id) } elseif ($Who -eq 'Blood') { @($p.Id) } else { @(Get-Process $(if ($Search) { "SearchHost" } else { "TextInputHost" }) -ErrorAction SilentlyContinue | ForEach-Object Id) } }
function BarRect { $ids = Ids; $h = $zero; while (($h = [U]::FindWindowEx($zero, $h, $none, $none)) -ne $zero) { $o = 0; [void][U]::GetWindowThreadProcessId($h, [ref]$o); if ($ids -contains $o -and [U]::IsWindowVisible($h)) { $q = Rect $h; if ($q.B - $q.T -gt 50 -and $q.B - $q.T -lt 120 -and $q.Rt - $q.L -gt 900) { return $q } } }; $null }
if ($Search) { if ($Who -eq 'Windows') { [T]::Key = 0x53 } else { [T]::With = 0x12; [T]::Key = 0x20 } }
function Front { $o = 0; [void][U]::GetWindowThreadProcessId([U]::GetForegroundWindow(), [ref]$o); (Get-Process -Id $o -ErrorAction SilentlyContinue).ProcessName }
$C = [System.Windows.Forms.Clipboard]; $had = $C::GetDataObject(); $kind = if ($C::ContainsFileDropList()) { 'files' } elseif ($C::ContainsImage()) { 'image' } elseif ($C::ContainsText()) { 'text' } else { '' }
$had = if ($kind -eq 'files') { $C::GetFileDropList() } elseif ($kind -eq 'image') { $C::GetImage() } elseif ($kind -eq 'text') { $C::GetText() }
try {
  Rest 6000
  if (-not $Search) { foreach ($t in 'Meet at the north entrance, 13:00', 'https://www.rust-lang.org/learn', '#2f7cf6', 'first copy', 'second copy') { $C::SetText($t); Rest 300 } }
  "$Who before the first use: $(Mem (Ids))"
  $rows = for ($i = 0; $i -lt $Rounds; $i++) {
    # The keyboard belongs to the backdrop, so that a paste could do no harm.
    Go ($wa.Left + 200) ($wa.Top + 300); Press 2 4; Rest 400
    $t = [T]::Open($true, ($wa.Left + $far), ($wa.Top + $(if ($far -eq 60) { 90 } elseif ($Search) { 100 } else { 300 })), 1100)
    if ($i -eq 0) { "in front: $(Front)" | Out-Host }
    if ($i -eq $Rounds - 1) { $script:while_open = Mem (Ids) }
    if ($t[3] -le 0.02) { 'did not open' | Out-Host }
    if ([U]::GetForegroundWindow() -ne $f.Handle) { [System.Windows.Forms.SendKeys]::SendWait('{ESC}') }
    Rest 500
    [pscustomobject]@{ First = $t[0]; Done = $t[1]; Looks = $t[2] }
  }
  "first time: visible $([int]$rows[0].First) ms, finished $([int]$rows[0].Done) ms"
  $x = $rows | Select-Object -Skip 1
  "then ({0} times): visible {1:0} ms ({2:0}-{3:0}), finished {4:0} ms ({5:0}-{6:0}), looks {7}" -f $x.Count, (Median $x.First), ($x.First | Measure-Object -Min).Minimum, ($x.First | Measure-Object -Max).Maximum, (Median $x.Done), ($x.Done | Measure-Object -Min).Minimum, ($x.Done | Measure-Object -Max).Maximum, (Median $x.Looks)
  "while open: $while_open"
  Rest 3000; "after closing: $(Mem (Ids))"
} finally {
  if ($Who -eq 'Rust') { Start-Process $orig -ArgumentList '--quit' -Wait } elseif ($Who -eq 'Blood' -and -not $p.HasExited) { Stop-Process -Id $p.Id }
  & "$PSScriptRoot\history_clean.ps1"
  if ($kind -eq 'text') { $C::SetText($had) } elseif ($kind -eq 'files') { $C::SetFileDropList($had) } elseif ($kind -eq 'image') { $C::SetImage($had) } else { $C::Clear() }
  [System.Windows.Forms.Cursor]::Position = $old; $f.Close()
}

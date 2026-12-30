# Times Alt+Tab, or with -Tasks the task manager from its start on and what it costs while open: -Who Rust, Blood or Windows.
# Over a plain backdrop. It takes no pictures to disk.
param([ValidateSet('Rust', 'Blood', 'Windows')][string]$Who, [string]$Exe, [int]$Rounds = 7, [switch]$Tasks)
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
  public static double[] Hold(int x, int y, int ms) { return Watch(x, y, ms, null, null, 0.01); }
  public static double[] Run(int x, int y, int ms, string exe, string how) { return Watch(x, y, ms, exe, how, 0.05); }
  public static int Pid; public static string Steps;
  public static void Up() { keybd_event(0x12, 0, 2, IntPtr.Zero); }
  static double[] Watch(int x, int y, int ms, string exe, string how, double least) {
    List<int[]> f = new List<int[]>(); List<double> t = new List<double>();
    f.Add(Look(x, y)); t.Add(0);
    Stopwatch sw = Stopwatch.StartNew();
    if (exe != null) { var s = new ProcessStartInfo(exe, how); s.UseShellExecute = false; Pid = Process.Start(s).Id; }
    else { keybd_event(0x12, 0, 0, IntPtr.Zero); keybd_event(9, 0, 0, IntPtr.Zero); keybd_event(9, 0, 2, IntPtr.Zero); }
    // Every look is small once it is thinned out, so all of them can be kept.
    while (sw.ElapsedMilliseconds < ms) { double at = sw.Elapsed.TotalMilliseconds; f.Add(Look(x, y)); t.Add(at); }
    int k = 0; while (k < f.Count - 1 && Differs(f[k], f[0]) < 0.01) k++;
    int e = f.Count - 1; while (e > 0 && Differs(f[e - 1], f[f.Count - 1]) <= least) e--;
    double all = Differs(f[0], f[f.Count - 1]);
    Steps = ""; for (int i = 1; i < f.Count; i++) { double d = Differs(f[i], f[i - 1]); if (d > 0.004) Steps += string.Format(" {0:0}ms:{1:0.0}%", t[i], d * 100); }
    if (exe == null) { keybd_event(0x1B, 0, 0, IntPtr.Zero); keybd_event(0x1B, 0, 2, IntPtr.Zero); System.Threading.Thread.Sleep(300); keybd_event(0x12, 0, 2, IntPtr.Zero); }
    return new double[] { t[k], t[e], f.Count, all };
  }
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
$env:SMOOTH_HOME = "$r0\.tools\original\home"; $env:SMOOTH_TEST = '1'; $env:BLOODY_SMOOTH_HOME = Join-Path $env:TEMP 'bloody-smooth-time-turn'
if ($Tasks -and $Who -eq 'Windows' -and (Get-Process Taskmgr -ErrorAction SilentlyContinue)) { 'a task manager is open already, try later'; return }
# As the one who asks. Otherwise Windows' task manager runs as administrator and could not be closed again from here.
$env:__COMPAT_LAYER = 'RunAsInvoker'
# Both are in the list of windows, so that going back and forth stays between them.
if (-not $Tasks) { $f.Text = 'Backdrop'; $f.ShowInTaskbar = $true; $g = New-Object System.Windows.Forms.Form; $g.Text = 'Harbour plan'; $g.StartPosition = 'Manual'; $g.Bounds = New-Object System.Drawing.Rectangle 300, 200, 700, 500; $g.Show(); $g.Activate(); Rest 300 }
$f.Show(); $f.Activate(); Rest 300; Go ($wa.Left + 200) ($wa.Top + 300); Press 2 4
[T]::Ready(1500, 600); $x = $wa.Left + [int](($wa.Width - 1500) / 2); $y = $wa.Top + 200; $p = $null
function Mine-Again { foreach ($px in ($wa.Left + 60), ($wa.Right - 60)) { foreach ($py in ($wa.Top + 90), ($wa.Bottom - 40), ($wa.Top + 300)) { if ([U]::GetForegroundWindow() -eq $f.Handle) { return }; if ([U]::WindowFromPoint((New-Object System.Drawing.Point $px, $py)) -eq $f.Handle) { Go $px $py; Press 2 4; Rest 200 } } } }
function Say($rows) { $r = @($rows | Select-Object -Skip 1); "first time: visible $([int]$rows[0].First) ms, finished $([int]$rows[0].Done) ms"; "then ({0} times): visible {1:0} ms ({2:0}-{3:0}), finished {4:0} ms ({5:0}-{6:0}), looks {7}" -f $r.Count, (Median $r.First), ($r.First | Measure-Object -Min).Minimum, ($r.First | Measure-Object -Max).Maximum, (Median $r.Done), ($r.Done | Measure-Object -Min).Minimum, ($r.Done | Measure-Object -Max).Maximum, (Median $r.Looks) }
try {
  if (-not $Tasks) {
    if ($Who -eq 'Rust') { $p = Start-Process $orig -ArgumentList '--try' -WorkingDirectory (Split-Path $orig) -PassThru } elseif ($Who -eq 'Blood') { $p = Start-Process $Exe -PassThru }
    Rest 4000
    $rows = for ($i = 0; $i -lt $Rounds; $i++) { Mine-Again; Rest 300; if ([U]::GetForegroundWindow() -ne $f.Handle) { 'the backdrop is not in front' | Out-Host }; $t = [T]::Hold($x, $y, 1100); "steps:$([T]::Steps)" | Out-Host; Rest 700; if ($t[3] -le 0.02) { 'did not open' | Out-Host }; [pscustomobject]@{ First = $t[0]; Done = $t[1]; Looks = $t[2] } }
    "$Who, Alt+Tab"; Say $rows
  } else {
    # Above the backdrop, so that only the window itself is measured.
    $f.TopMost = $false; $f.Activate(); Rest 300
    $prog = if ($Who -eq 'Blood') { (Resolve-Path $Exe).Path } else { "$env:SystemRoot\System32\Taskmgr.exe" }; $how = if ($Who -eq 'Blood') { '--tasks' } else { '' }
    $rows = for ($i = 0; $i -lt 4; $i++) {
      $f.Activate(); Rest 300; $t = [T]::Run($x, $y, 3500, $prog, $how); "steps: $([T]::Steps)" | Out-Host
      # Windows' own hands over to another process. None was open before, so all are those of this run.
      if ($Who -eq 'Windows') { $ids = @(Get-Process Taskmgr -ErrorAction SilentlyContinue | ForEach-Object Id) } else { $ids = @([T]::Pid) }
      if ($i -lt 3) { $ids | ForEach-Object { Stop-Process -Id $_ -Force }; Rest 700 }
      [pscustomobject]@{ First = $t[0]; Done = $t[1]; Looks = $t[2] }
    }
    "$Who, task manager"; Say $rows
    Rest 6000; $ids = @($ids | Where-Object { Get-Process -Id $_ -ErrorAction SilentlyContinue }); $q = Get-Process -Id $ids[0]; $a = $q.TotalProcessorTime.TotalMilliseconds; $s = [Diagnostics.Stopwatch]::StartNew(); Rest 15000
    $q.Refresh(); "while open: $(Mem $ids), processor {0:0.000} %, whole computer" -f (($q.TotalProcessorTime.TotalMilliseconds - $a) / $s.ElapsedMilliseconds / [Environment]::ProcessorCount * 100)
  }
} finally {
  [T]::Up()
  if ($Tasks) { $ids | ForEach-Object { Stop-Process -Id $_ -Force -ErrorAction SilentlyContinue } }
  if ($Who -eq 'Rust' -and $p) { Start-Process $orig -ArgumentList '--quit' -Wait } elseif ($p -and -not $p.HasExited) { Stop-Process -Id $p.Id }
  [System.Windows.Forms.Cursor]::Position = $old; $f.Close()
}

# Compares the bars: -Part open times how fast each is on the screen, -Part rest reads memory and processor use at rest.
param([ValidateSet('open', 'rest')][string]$Part, [string]$Blood, [int]$Rounds = 8, [int]$RestSeconds = 35, [string]$Islands)
$ErrorActionPreference = 'Stop'
$r = Split-Path $PSScriptRoot; $orig = "$r\.tools\original\smooth-desktop.exe"
$env:SMOOTH_HOME = "$r\.tools\original\home"; $env:SMOOTH_TEST = '1'; $env:BLOODY_SMOOTH_HOME = Join-Path $env:TEMP 'bloody-smooth-bars'
# With -Islands, a settings folder of the Rust version that has the three extra islands, ours has the same ones.
if ($Islands) { $env:SMOOTH_HOME = $Islands; $env:BLOODY_SMOOTH_HOME += '-more'; [void](New-Item -ItemType Directory -Force $env:BLOODY_SMOOTH_HOME); "name=Ada`ndisk=0`nmemory=0`nprocessor=0`ntray=0`nscreen_time=1`ngithub=1`nwallpaper=1`ngithub_name=laroping" | Set-Content "$env:BLOODY_SMOOTH_HOME\settings.txt" -Encoding ASCII }
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type @'
using System; using System.Collections.Generic; using System.Diagnostics; using System.Runtime.InteropServices;
public class B {
  [DllImport("user32")] public static extern bool SetProcessDpiAwarenessContext(IntPtr v);
  [DllImport("user32")] static extern IntPtr GetDC(IntPtr h);
  [DllImport("user32")] static extern int ReleaseDC(IntPtr h, IntPtr d);
  [DllImport("gdi32")] static extern IntPtr CreateCompatibleDC(IntPtr d);
  [DllImport("gdi32")] static extern bool DeleteDC(IntPtr d);
  [DllImport("gdi32")] static extern bool DeleteObject(IntPtr o);
  [DllImport("gdi32")] static extern IntPtr SelectObject(IntPtr d, IntPtr o);
  [DllImport("gdi32")] static extern bool BitBlt(IntPtr d, int x, int y, int w, int h, IntPtr s, int sx, int sy, uint op);
  [StructLayout(LayoutKind.Sequential)] struct BMI { public int Size, W, H; public short Planes, Bits; public int C, S, X, Y, U, I, P; }
  [DllImport("gdi32")] static extern IntPtr CreateDIBSection(IntPtr d, ref BMI b, uint u, out IntPtr p, IntPtr s, uint o);
  [DllImport("kernel32")] static extern bool QueryProcessCycleTime(IntPtr p, out ulong c);
  public static ulong Cycles(Process p) { ulong c; QueryProcessCycleTime(p.Handle, out c); return c; }
  static double Differs(int[] a, int[] b) { int d = 0; for (int i = 0; i < a.Length; i++) for (int s = 0; s < 24; s += 8) if (Math.Abs((a[i] >> s & 255) - (b[i] >> s & 255)) > 12) { d++; break; } return (double)d / a.Length; }
  // Starts a program and watches this part of the screen. Gives the milliseconds until anything shows and until it looks finished.
  public static double[] Open(string exe, string args, int x, int y, int w, int h, int ms, out int pid) {
    IntPtr scr = GetDC(IntPtr.Zero), mem = CreateCompatibleDC(scr), bits; BMI b = new BMI(); b.Size = 40; b.W = w; b.H = -h; b.Planes = 1; b.Bits = 32;
    IntPtr bmp = CreateDIBSection(scr, ref b, 0, out bits, IntPtr.Zero, 0); SelectObject(mem, bmp);
    List<int[]> f = new List<int[]>(); List<double> t = new List<double>(); int[] row = new int[w * h];
    Stopwatch sw = new Stopwatch(); pid = 0;
    while (t.Count == 0 || sw.ElapsedMilliseconds < ms) {
      double at = sw.Elapsed.TotalMilliseconds;
      BitBlt(mem, 0, 0, w, h, scr, x, y, 0x00CC0020); Marshal.Copy(bits, row, 0, w * h);
      int[] s = new int[(w / 4) * (h / 4)]; int n = 0; for (int j = 0; j < h / 4; j++) for (int i = 0; i < w / 4; i++) s[n++] = row[j * 4 * w + i * 4];
      f.Add(s); t.Add(at);
      if (pid == 0) { ProcessStartInfo q = new ProcessStartInfo(exe, args); q.UseShellExecute = false; q.WorkingDirectory = System.IO.Path.GetDirectoryName(exe); sw.Start(); pid = Process.Start(q).Id; }
      System.Threading.Thread.Sleep(1);
    }
    DeleteDC(mem); DeleteObject(bmp); ReleaseDC(IntPtr.Zero, scr);
    int k = 0; while (k < f.Count - 1 && Differs(f[k], f[0]) < 0.01) k++;
    int e = f.Count - 1; while (e > 0 && Differs(f[e - 1], f[f.Count - 1]) <= 0.02) e--;
    return new double[] { t[k], t[e], f.Count };
  }
}
'@
[void][B]::SetProcessDpiAwarenessContext([IntPtr](-4))
function Median($v) { $s = @($v | Sort-Object); $n = $s.Count; if ($n % 2) { $s[($n - 1) / 2] } else { ($s[$n / 2 - 1] + $s[$n / 2]) / 2 } }
function Stop-Rust { Start-Process $orig -ArgumentList '--quit' -Wait }
$bat = Get-CimInstance Win32_Battery; "power: status $($bat.BatteryStatus) (1 = on battery), $($bat.EstimatedChargeRemaining)%"
if ($Part -eq 'open') {
  $wa = [System.Windows.Forms.Screen]::PrimaryScreen.WorkingArea
  $f = New-Object System.Windows.Forms.Form; $f.FormBorderStyle = 'None'; $f.StartPosition = 'Manual'; $f.ShowInTaskbar = $false; $f.TopMost = $true; $f.BackColor = [System.Drawing.Color]::FromArgb(200, 210, 225)
  $f.Bounds = New-Object System.Drawing.Rectangle $wa.Left, ($wa.Bottom - 160), $wa.Width, 160
  $f.Show(); 1..20 | ForEach-Object { [System.Windows.Forms.Application]::DoEvents(); Start-Sleep -Milliseconds 15 }
  $rows = for ($i = 0; $i -le $Rounds; $i++) { foreach ($a in 'Rust', 'Blood') {
    $id = 0
    if ($a -eq 'Rust') { $t = [B]::Open($orig, '--try', $wa.Left + 160, $wa.Bottom - 85, $wa.Width - 320, 75, 1500, [ref]$id); Stop-Rust } else { $t = [B]::Open($Blood, '', $wa.Left + 160, $wa.Bottom - 85, $wa.Width - 320, 75, 1500, [ref]$id) }
    $p = Get-Process -Id $id -ErrorAction SilentlyContinue; if ($p) { if (-not $p.WaitForExit($(if ($a -eq 'Rust') { 2000 } else { 1 }))) { Stop-Process -Id $id -Force } }
    1..15 | ForEach-Object { [System.Windows.Forms.Application]::DoEvents(); Start-Sleep -Milliseconds 15 }
    if ($i) { [pscustomobject]@{ App = $a; First = $t[0]; Done = $t[1]; Frames = $t[2] } }
  } }
  $f.Close()
  foreach ($g in $rows | Group-Object App) { "{0,-6} first pixels {1:0} ms ({2:0}-{3:0}), finished {4:0} ms ({5:0}-{6:0}), looks per run {7}" -f $g.Name, (Median $g.Group.First), ($g.Group.First | Measure-Object -Min).Minimum, ($g.Group.First | Measure-Object -Max).Maximum, (Median $g.Group.Done), ($g.Group.Done | Measure-Object -Min).Minimum, ($g.Group.Done | Measure-Object -Max).Maximum, (Median $g.Group.Frames) }
  return
}
$mhz = (Get-ItemProperty 'HKLM:\HARDWARE\DESCRIPTION\System\CentralProcessor\0').'~MHz'
$run = @(
  [pscustomobject]@{ Name = 'Windows explorer.exe'; P = (Get-Process explorer | Sort-Object StartTime | Select-Object -First 1); Mine = $false; C = 0 }
  [pscustomobject]@{ Name = 'Rust bar'; P = (Start-Process $orig -ArgumentList '--try' -WorkingDirectory (Split-Path $orig) -PassThru); Mine = $true; C = 0 }
  [pscustomobject]@{ Name = 'Blood bar'; P = (Start-Process $Blood -PassThru); Mine = $true; C = 0 })
Start-Sleep 10
foreach ($x in $run) { $x.C = [B]::Cycles($x.P) }
$clock = [Diagnostics.Stopwatch]::StartNew(); Start-Sleep $RestSeconds
foreach ($x in $run) {
  $c = ([B]::Cycles($x.P) - $x.C) / ($mhz * 1e6) / $clock.Elapsed.TotalSeconds / [Environment]::ProcessorCount * 100
  $m = Get-CimInstance Win32_PerfRawData_PerfProc_Process -Filter "IDProcess=$($x.P.Id)"; $x.P.Refresh()
  "{0,-21} cpu {1:0.0000} %, private {2:0.0} MB, private in RAM {3:0.0} MB, threads {4}" -f $x.Name, $c, ($m.PrivateBytes / 1MB), ($m.WorkingSetPrivate / 1MB), $x.P.Threads.Count
}
Stop-Rust
foreach ($x in $run) { if ($x.Mine -and -not $x.P.HasExited) { Stop-Process -Id $x.P.Id -Force } }

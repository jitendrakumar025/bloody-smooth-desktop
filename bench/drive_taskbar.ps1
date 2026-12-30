# Tries hiding the real taskbar of Windows, and what happens with two copies. The bar has settings of its own and hides itself, so
# that one that is in use is not disturbed. The taskbar goes and comes back several times. -State also starts from a taskbar that
# is always there, and puts the choice of the person back at the end.
param([string]$Exe, [switch]$State)
Add-Type @'
using System; using System.Text; using System.Runtime.InteropServices;
public class T {
  [StructLayout(LayoutKind.Sequential)] public struct R { public int L, T, R_, B; }
  [StructLayout(LayoutKind.Sequential)] public struct A { public int cb; public IntPtr h; public uint m, e; public R r; public IntPtr l; }
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr FindWindowEx(IntPtr p, IntPtr a, string c, string t);
  [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint p);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] static extern bool SystemParametersInfo(int a, int b, ref R r, int c);
  [DllImport("shell32.dll")] static extern IntPtr SHAppBarMessage(int m, ref A a);
  public static string Bars() { string s = ""; foreach (var c in new[] { "Shell_TrayWnd", "Shell_SecondaryTrayWnd" }) for (IntPtr h = IntPtr.Zero; (h = FindWindowEx(IntPtr.Zero, h, c, null)) != IntPtr.Zero;) s += IsWindowVisible(h) ? "1" : "0"; return s; }
  public static int Alone() { var a = new A(); a.cb = Marshal.SizeOf(a); return (int)SHAppBarMessage(4, ref a) & 1; }
  public static void SetAlone(int on) { var a = new A(); a.cb = Marshal.SizeOf(a); a.h = FindWindowEx(IntPtr.Zero, IntPtr.Zero, "Shell_TrayWnd", null); a.l = (IntPtr)on; SHAppBarMessage(10, ref a); }
  public static int Bottom() { var r = new R(); SystemParametersInfo(48, 0, ref r, 0); return r.B; }
  public static IntPtr BarOf(int pid) { for (IntPtr h = IntPtr.Zero; (h = FindWindowEx(IntPtr.Zero, h, "BloodySmooth", "Bloody Smooth bar")) != IntPtr.Zero;) { uint p; GetWindowThreadProcessId(h, out p); if (p == pid) return h; } return IntPtr.Zero; }
}
'@
[void][T]::SetProcessDPIAware(); Add-Type -AssemblyName System.Windows.Forms
$script:failed = 0
function Check($what, $ok) { if ($ok) { "ok    $what" } else { "FAIL  $what"; $script:failed++ } }
function Until($ms, $what) { $t = [Environment]::TickCount; do { if (& $what) { return $true }; Start-Sleep -Milliseconds 60 } while ([Environment]::TickCount - $t -lt $ms); $false }
$work = "$env:TEMP\bloody-smooth-taskbar"; if (Test-Path $work) { Remove-Item -LiteralPath $work -Recurse -Force }
[void](New-Item -ItemType Directory "$work\home", "$work\two"); Copy-Item $Exe "$work\bar.exe"; Copy-Item $Exe "$work\two\bar.exe"
"win_key=0`nalt_tab=0`nalt_space=0`nwin_v=0`nvolume_keys=0`nwin_e=0`nown_tasks=0`nupdates=0`ntray=0`nhide=2" | Set-Content "$work\home\settings.txt" -Encoding ASCII
$env:BLOODY_SMOOTH_HOME = "$work\home"; $env:BLOODY_SMOOTH_TEST_TASKBAR = '1'; $env:BLOODY_SMOOTH_TEST_ALONE = '1'; $env:BLOODY_SMOOTH_SILENT = '1'
$note = "$work\home\taskbar.txt"
function Mine { @(Get-CimInstance Win32_Process -Filter "Name='bar.exe'" | Where-Object { $_.ExecutablePath -like "$work\*" }) }
function Start-Bar($f = "$work\bar.exe") { $p = Start-Process $f -PassThru; [void]$p.Handle; $p }
function Hidden { [T]::Bars() -match '^0+$' }
function Shown { [T]::Bars() -match '^1+$' }
$was = [T]::Alone(); $all = [T]::Bars().Length
try {
  Check "the taskbar is there at first ($all)" (Shown)
  $p = Start-Bar
  Check 'it goes' (Until 5000 { Hidden }); Check "the note ($(Get-Content $note))" ((Get-Content $note) -eq "$($p.Id) $was")
  Check 'one guard, no child of the bar' (Until 3000 { $g = @(Mine | Where-Object CommandLine -match '--guard'); $g.Count -eq 1 -and $g[0].CommandLine -match '--guards' -and -not (Get-Process -Id $g[0].ParentProcessId -ErrorAction SilentlyContinue) })
  $g = @(Mine | Where-Object CommandLine -match '--guards')[0]; if ($g) { "the guard has {0:n1} MB of its own" -f ((Get-Process -Id $g.ProcessId).PrivateMemorySize64 / 1MB) }
  # The pointer rests at the edge of each screen.
  $old = [Windows.Forms.Cursor]::Position; $seen = 0
  foreach ($s in [Windows.Forms.Screen]::AllScreens) { [void][T]::SetCursorPos($s.Bounds.Left + 60, $s.Bounds.Bottom - 1); for ($i = 0; $i -lt 40; $i++) { if (-not (Hidden)) { $seen++ }; Start-Sleep -Milliseconds 40 } }
  [void][T]::SetCursorPos($old.X, $old.Y)
  Check "it stays away at the edge ($seen of $(40 * [Windows.Forms.Screen]::AllScreens.Count) looks saw it)" ($seen -eq 0)
  $q = Start-Bar; Check 'the same program does not start twice' ($q.WaitForExit(6000) -and -not $p.HasExited)
  $r = Start-Bar "$work\two\bar.exe"; Check 'another file takes its place' ($p.WaitForExit(9000) -and (Until 4000 { [T]::BarOf($r.Id) -ne [IntPtr]::Zero }))
  Check 'and hides the taskbar' (Until 4000 { (Hidden) -and (Get-Content $note -ErrorAction SilentlyContinue) -eq "$($r.Id) $was" })
  Stop-Process -Id $r.Id -Force
  Check 'after a crash it comes back' (Until 5000 { (Shown) -and -not (Test-Path $note) }); Check 'as it was' ([T]::Alone() -eq $was); Check 'and the guards end' (Until 3000 { (Mine).Count -eq 0 })
  if ($State) {
    [T]::SetAlone(0); [void](Until 3000 { [T]::Alone() -eq 0 }); Start-Sleep 1; $b = [T]::Bottom()
    $p = Start-Bar; Check "its place is free too ($b, then $([void](Until 5000 { (Hidden) -and [T]::Bottom() -gt $b }); [T]::Bottom()))" ((Hidden) -and [T]::Bottom() -gt $b)
    [void](Until 3000 { [T]::BarOf($p.Id) -ne [IntPtr]::Zero }); [void][T]::PostMessage([T]::BarOf($p.Id), 0x10, [IntPtr]::Zero, [IntPtr]::Zero)
    Check 'quitting brings it back' ($p.WaitForExit(8000) -and (Until 3000 { Shown })); Check 'always there again, as before' (Until 3000 { [T]::Alone() -eq 0 -and [T]::Bottom() -eq $b }); Check 'no note is left' (-not (Test-Path $note))
  }
} finally {
  Mine | ForEach-Object { Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue }; Start-Sleep -Milliseconds 500
  if (-not (Shown)) { Start-Process "$work\bar.exe" '--restore' -Wait }
  if ([T]::Alone() -ne $was) { [T]::SetAlone($was) }
  "at the end: $([T]::Bars()), hides itself: $([T]::Alone()) (was $was)"
}
"$script:failed failed"

# Music with a cover in the pill and the panel, and the reminder ten minutes before a plan. Takes up to 75 seconds.
param([string]$Exe, [string]$Dir, [int]$Apps, [switch]$Quick)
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
$env:BLOODY_SMOOTH_HOME = Join-Path $env:TEMP 'bloody-smooth-drive-home'
if (Test-Path "$env:BLOODY_SMOOTH_HOME\home.txt") { Remove-Item "$env:BLOODY_SMOOTH_HOME\home.txt" }
$clip = [System.Windows.Forms.Clipboard]::GetText(); $log = Join-Path $env:TEMP 'bloody-smooth-player.txt'; $player = $null
[void](New-Item -ItemType Directory -Force $env:BLOODY_SMOOTH_HOME)
$now = Get-Date; $day = [int][math]::Floor(($now.Date - [datetime]'1970-01-01').TotalDays)
[IO.File]::WriteAllText("$env:BLOODY_SMOOTH_HOME\home.txt", "p`t$day`t$($now.Hour * 60 + $now.Minute + 11)`tTea")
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
  $player = Start-Process powershell -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$PSScriptRoot\test_player.ps1`" -Log `"$log`" -Cover" -WindowStyle Hidden -PassThru
  Check 'the test player plays' (Until 9000 { (Test-Path $log) -and (Get-Content $log) -eq 'Playing' })
  Rest 1500; Shot 'music-0-pill'; Open-Home; Shot 'music-1-panel'; Keys '{ESC}'
  Stop-Process -Id $player.Id; Rest 2500; Check 'the bar lives on when the player dies' (-not $p.HasExited)
  for ($i = 0; $i -lt 2; $i++) { $player = Start-Process powershell -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$PSScriptRoot\test_player.ps1`" -Log `"$log`" -Cover -Seconds 5" -WindowStyle Hidden -PassThru; [void]$player.WaitForExit(12000); Rest 800 }
  Check 'and when players come and go' (-not $p.HasExited)
  $toast = Start-Process powershell -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$PSScriptRoot\test_toast.ps1`" -Seconds 9" -WindowStyle Hidden -PassThru
  Rest 5500; Shot 'music-3-code'; $q = Rect (Bar); Go ($q.Rt - [int]((52 + 42 * $Apps + 8 + 70) * $k)) ($q.T + [int](23 * $k)); Press 2 4; Rest 400
  Check 'a click on the pill copies the login code' ([System.Windows.Forms.Clipboard]::GetText() -eq '482913')
  Check 'without opening the panel' (-not (IsOpen)); [void]$toast.WaitForExit(12000)
  if ($Quick) { return }
  while ((Get-Date).Minute -eq $now.Minute) { Rest 200 }
  Rest 3000; Shot 'music-2-reminder'
} finally {
  if ($clip) { [System.Windows.Forms.Clipboard]::SetText($clip) }
  if ($player -and -not $player.HasExited) { Stop-Process -Id $player.Id }
  if (-not $p.HasExited) { Stop-Process -Id $p.Id }
  [System.Windows.Forms.Cursor]::Position = $old; $f.Close()
}
"$script:bad failed"

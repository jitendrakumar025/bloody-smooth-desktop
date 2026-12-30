# Shows the bar over a plain coloured window, saves a picture of just that part of the screen, and closes both.
param([string]$Exe, [string]$Png, [int]$WaitMs = 5000)
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices;
public class Look {
  public struct R { public int L, T, Rt, B; }
  [DllImport("user32.dll")] public static extern bool SetProcessDpiAwarenessContext(IntPtr v);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindowEx(IntPtr p, IntPtr a, string c, string t);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out R r);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
}
'@
[void][Look]::SetProcessDpiAwarenessContext([IntPtr](-4))
$wa = [System.Windows.Forms.Screen]::PrimaryScreen.WorkingArea
$f = New-Object System.Windows.Forms.Form
$f.FormBorderStyle = 'None'; $f.StartPosition = 'Manual'; $f.ShowInTaskbar = $false; $f.TopMost = $true
$f.Bounds = New-Object System.Drawing.Rectangle $wa.Left, ($wa.Bottom - 160), $wa.Width, 160
$f.add_Paint({ param($s, $e)
  $b = New-Object System.Drawing.Drawing2D.LinearGradientBrush $s.ClientRectangle, ([System.Drawing.Color]::FromArgb(34, 60, 110)), ([System.Drawing.Color]::FromArgb(170, 70, 120)), 0
  $e.Graphics.FillRectangle($b, $s.ClientRectangle); $e.Graphics.DrawString('Test window of Bloody Smooth. It closes by itself.', $s.Font, [System.Drawing.Brushes]::White, 20, 124) })
$f.Show(); [System.Windows.Forms.Application]::DoEvents()
$env:BLOODY_SMOOTH_HOME = Join-Path $env:TEMP 'bloody-smooth-look'
$p = Start-Process $Exe -PassThru
$end = (Get-Date).AddMilliseconds($WaitMs)
while ((Get-Date) -lt $end) { [System.Windows.Forms.Application]::DoEvents(); Start-Sleep -Milliseconds 20 }
if ($p.HasExited) { "ended by itself, code $($p.ExitCode)"; $f.Close(); return }
$h = [IntPtr]::Zero; $mine = [IntPtr]::Zero
while (($h = [Look]::FindWindowEx([IntPtr]::Zero, $h, [NullString]::Value, 'Bloody Smooth bar')) -ne [IntPtr]::Zero) { $o = 0; [void][Look]::GetWindowThreadProcessId($h, [ref]$o); if ($o -eq $p.Id) { $mine = $h } }
$r = New-Object Look+R; [void][Look]::GetWindowRect($mine, [ref]$r)
$q = Get-Process -Id $p.Id
"window $($r.L),$($r.T) $($r.Rt - $r.L)x$($r.B - $r.T), private $([math]::Round($q.PrivateMemorySize64/1MB,1)) MB, in RAM $([math]::Round($q.WorkingSet64/1MB,1)) MB, cpu $($q.TotalProcessorTime.TotalMilliseconds) ms"
$bmp = New-Object System.Drawing.Bitmap $f.Width, $f.Height
$g = [System.Drawing.Graphics]::FromImage($bmp); $g.CopyFromScreen($f.Left, $f.Top, 0, 0, $bmp.Size); $bmp.Save($Png)
Stop-Process -Id $p.Id; $f.Close()

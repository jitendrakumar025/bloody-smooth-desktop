# Pictures of folder windows without mouse or keys: see.ps1 -Exe program -Args text -Out file [-W -Tall in pixels] [-Explorer folder]
param([string]$Exe, [string]$Line, [string]$Out, [int]$W, [int]$Tall, [string]$Explorer, [int]$Wait = 1500)
Add-Type -AssemblyName System.Drawing
Add-Type 'using System; using System.Runtime.InteropServices; public class V { public struct R { public int l, t, r, b; } [DllImport("user32")] public static extern bool SetProcessDpiAwarenessContext(IntPtr v); [DllImport("user32")] public static extern bool GetWindowRect(IntPtr h, out R r); [DllImport("user32")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f); [DllImport("user32")] public static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int w, int t, uint f); [DllImport("dwmapi")] public static extern int DwmGetWindowAttribute(IntPtr h, int a, out R r, int n); }'
[void][V]::SetProcessDpiAwarenessContext([IntPtr]-4)
if ($Explorer) {
  $shell = New-Object -ComObject Shell.Application; $had = @($shell.Windows() | % { $_.HWND })
  Start-Process explorer.exe "`"$Explorer`""; for ($i = 0; $i -lt 60 -and -not $x; $i++) { Start-Sleep -Milliseconds 100; $x = $shell.Windows() | ? { $had -notcontains $_.HWND } | select -First 1 }
  if (-not $x) { 'no window of its own'; exit 1 }; $h = [IntPtr]$x.HWND
} else { $p = Start-Process $Exe $Line -PassThru; for ($i = 0; $i -lt 60 -and -not ($h -and $h -ne [IntPtr]::Zero); $i++) { Start-Sleep -Milliseconds 100; $p.Refresh(); $h = $p.MainWindowHandle } }
if (-not $h -or $h -eq [IntPtr]::Zero) { "no window; exit code $(if ($p.HasExited) { $p.ExitCode } else { 'still running' })"; if (-not $p.HasExited) { Stop-Process -Id $p.Id }; exit 1 }
Start-Sleep -Milliseconds 700; $r = New-Object V+R
[void][V]::GetWindowRect($h, [ref]$r); "opened at $($r.r - $r.l) x $($r.b - $r.t)"
if ($W) { [void][V]::SetWindowPos($h, [IntPtr]::Zero, 100, 60, $W, $Tall, 0x14) }
Start-Sleep -Milliseconds $Wait; [void][V]::GetWindowRect($h, [ref]$r); $b = New-Object Drawing.Bitmap ($r.r - $r.l), ($r.b - $r.t); $g = [Drawing.Graphics]::FromImage($b); $dc = $g.GetHdc(); [void][V]::PrintWindow($h, $dc, 2); $g.ReleaseHdc($dc); $b.Save($Out); "now $($b.Width) x $($b.Height)"
if ($x) { $x.Quit() } elseif (-not $p.CloseMainWindow() -or -not $p.WaitForExit(2000)) { Stop-Process -Id $p.Id -ErrorAction SilentlyContinue }

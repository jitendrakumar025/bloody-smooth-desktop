# The icons and the taskbar names that the windows of a program tell Windows, as a picture: icons.ps1 -Exe program -Out file
param([string]$Exe, [string]$Out)
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices;
public class I {
  [DllImport("user32")] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("shell32")] static extern int SHGetPropertyStoreForWindow(IntPtr h, ref Guid i, out S s);
  [StructLayout(LayoutKind.Sequential, Pack = 4)] public struct K { public Guid g; public uint n; }
  [StructLayout(LayoutKind.Explicit, Size = 24)] public struct V { [FieldOffset(0)] public ushort t; [FieldOffset(8)] public IntPtr p; }
  [ComImport, Guid("886d8eeb-8cf2-4446-8d02-cdba1dbdcf99"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)] interface S { void C(out uint n); void A(uint i, out K k); void G(ref K k, out V v); }
  public static string Told(IntPtr h, uint n) { Guid i = typeof(S).GUID; S s; if (SHGetPropertyStoreForWindow(h, ref i, out s) != 0) return "?"; K k = new K(); k.g = new Guid("9F4C2855-9F79-4B39-A8D0-E1D42DE1D5F3"); k.n = n; V v; s.G(ref k, out v); return v.t == 31 ? Marshal.PtrToStringUni(v.p) : ""; }
}
'@
$b = New-Object Drawing.Bitmap 200, 120; $g = [Drawing.Graphics]::FromImage($b); $g.Clear([Drawing.Color]::FromArgb(32, 32, 32)); $y = 8
foreach ($a in "--files `"$PSScriptRoot\sample`"", '--tasks') {
  $p = Start-Process $Exe $a -PassThru; for ($i = 0; $i -lt 40 -and $p.MainWindowHandle -eq [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 100; $p.Refresh() }; $h = $p.MainWindowHandle
  $x = 8; foreach ($w in 1, 0) { $c = [I]::SendMessageW($h, 0x7F, [IntPtr]$w, [IntPtr]::Zero); if ($c -ne [IntPtr]::Zero) { $g.DrawIcon([Drawing.Icon]::FromHandle($c), $x, $y) }; $x += 70 }; $y += 56
  "$a"; foreach ($n in 5, 4, 3, 2) { '  ' + [I]::Told($h, $n).Replace((Split-Path $Exe), '') }
  if (-not $p.CloseMainWindow() -or -not $p.WaitForExit(2000)) { Stop-Process -Id $p.Id }
}
$b.Save($Out)

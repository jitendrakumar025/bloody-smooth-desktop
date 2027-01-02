# Drives what came to the folder window since 0.20, with the real mouse and keys on throwaway files: -Part undo, wipe, drag, tiles, look, zip, many, views, bin, pane, far or frame.
# The bin part uses a made-up Recycle Bin, never the real one. The far part uses a made-up network and only writes down what would be started as administrator.
# The clipboard gets its text back at the end; the undo part does not start when it holds anything else.
param([string]$Exe, [string]$Dir, [ValidateSet('undo', 'wipe', 'drag', 'tiles', 'look', 'zip', 'many', 'views', 'bin', 'pane', 'far', 'frame')][string]$Part = 'undo', [switch]$Light)
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type @'
using System; using System.Drawing; using System.Drawing.Imaging; using System.IO; using System.Runtime.InteropServices; using System.Text;
public class U {
  public struct R { public int L, T, Rt, B; }
  public struct LI { public uint size, time; }
  [DllImport("user32")] public static extern bool SetProcessDpiAwarenessContext(IntPtr v);
  [DllImport("user32", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindowEx(IntPtr p, IntPtr a, string c, string t);
  [DllImport("user32", CharSet = CharSet.Unicode)] public static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
  [DllImport("user32", CharSet = CharSet.Unicode)] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, string l);
  [DllImport("user32", CharSet = CharSet.Unicode)] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, StringBuilder l);
  [DllImport("user32")] public static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32")] public static extern bool GetWindowRect(IntPtr h, out R r);
  [DllImport("user32")] public static extern bool ClientToScreen(IntPtr h, ref Point p);
  [DllImport("user32")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32", CharSet = CharSet.Unicode)] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  [DllImport("user32")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32")] public static extern IntPtr WindowFromPoint(Point p);
  [DllImport("user32")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32")] public static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int w, int t, uint f);
  [DllImport("user32")] public static extern void mouse_event(uint f, int x, int y, int d, IntPtr e);
  [DllImport("user32")] public static extern void keybd_event(byte v, byte s, uint f, IntPtr e);
  [DllImport("user32")] public static extern bool GetLastInputInfo(ref LI l);
  // Moves the mouse with the button held and lets it go, from a thread of its own, while a drag of this program goes on here.
  public static void Carry(int x, int y, int tx, int ty) {
    new System.Threading.Thread(delegate() {
      System.Threading.Thread.Sleep(300);
      for (int i = 1; i <= 16; i++) { int k = Math.Min(i, 12); SetCursorPos(x + (tx - x) * k / 12, y + (ty - y) * k / 12); mouse_event(1, 0, 0, 0, IntPtr.Zero); System.Threading.Thread.Sleep(40); }
      mouse_event(4, 0, 0, 0, IntPtr.Zero);
    }).Start();
  }
  [DllImport("user32", CharSet = CharSet.Unicode)] static extern int GetMenuStringW(IntPtr m, uint i, StringBuilder s, int n, uint f);
  [DllImport("user32")] static extern int GetMenuItemCount(IntPtr m);
  [DllImport("user32")] static extern bool GetMenuItemRect(IntPtr h, IntPtr m, uint i, out R r);
  [DllImport("user32")] static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  // The middle of the line of an open menu that starts with a text, or nothing.
  public static bool Line(uint pid, string text, out Point p) {
    p = new Point(); IntPtr h = IntPtr.Zero;
    while ((h = FindWindowEx(IntPtr.Zero, h, "#32768", null)) != IntPtr.Zero) {
      uint o; GetWindowThreadProcessId(h, out o); if (o != pid || !IsWindowVisible(h)) continue;
      IntPtr m = SendMessageW(h, 0x1E1, IntPtr.Zero, IntPtr.Zero);
      for (uint i = 0; i < GetMenuItemCount(m); i++) { StringBuilder s = new StringBuilder(200); GetMenuStringW(m, i, s, 200, 0x400); R r; if (s.ToString().StartsWith(text) && GetMenuItemRect(IntPtr.Zero, m, i, out r)) { p = new Point((r.L + r.Rt) / 2, (r.T + r.B) / 2); return true; } }
    }
    return false;
  }
  public static uint Idle() { LI l = new LI(); l.size = 8; GetLastInputInfo(ref l); return (uint)Environment.TickCount - l.time; }
  [DllImport("avifil32")] static extern void AVIFileInit();
  [DllImport("avifil32", CharSet = CharSet.Unicode)] static extern int AVIFileOpenW(out IntPtr f, string p, uint m, IntPtr h);
  [DllImport("avifil32")] static extern int AVIFileCreateStreamW(IntPtr f, out IntPtr s, byte[] info);
  [DllImport("avifil32")] static extern int AVIStreamSetFormat(IntPtr s, int at, byte[] f, int n);
  [DllImport("avifil32")] static extern int AVIStreamWrite(IntPtr s, int at, int n, byte[] d, int k, uint fl, IntPtr a, IntPtr b);
  [DllImport("avifil32")] static extern uint AVIStreamRelease(IntPtr s);
  [DllImport("avifil32")] static extern uint AVIFileRelease(IntPtr f);
  // A film of one colour without sound, w x h, ten pictures a second.
  public static void Film(string path, int w, int h, int n, Color c) {
    AVIFileInit(); IntPtr f, s; byte[] i = new byte[204], b = new byte[40], d = new byte[w * h * 3];
    Encoding.ASCII.GetBytes("vids").CopyTo(i, 0); BitConverter.GetBytes(1).CopyTo(i, 20); BitConverter.GetBytes(10).CopyTo(i, 24); BitConverter.GetBytes(d.Length).CopyTo(i, 36);
    BitConverter.GetBytes(w).CopyTo(i, 60); BitConverter.GetBytes(h).CopyTo(i, 64);
    BitConverter.GetBytes(40).CopyTo(b, 0); BitConverter.GetBytes(w).CopyTo(b, 4); BitConverter.GetBytes(h).CopyTo(b, 8); b[12] = 1; b[14] = 24; BitConverter.GetBytes(d.Length).CopyTo(b, 20);
    for (int k = 0; k < d.Length; k += 3) { d[k] = c.B; d[k + 1] = c.G; d[k + 2] = c.R; }
    AVIFileOpenW(out f, path, 0x1001, IntPtr.Zero); AVIFileCreateStreamW(f, out s, i); AVIStreamSetFormat(s, 0, b, 40);
    for (int k = 0; k < n; k++) AVIStreamWrite(s, k, 1, d, d.Length, 16, IntPtr.Zero, IntPtr.Zero);
    AVIStreamRelease(s); AVIFileRelease(f);
  }
  static void Big(Stream s, uint v, int n) { for (int i = n - 1; i >= 0; i--) s.WriteByte((byte)(v >> 8 * i)); }
  // A Photoshop file of one colour, with packed lines or plain ones.
  public static void Photoshop(string path, int w, int h, Color c, bool packed) {
    using (Stream s = File.Create(path)) {
      s.Write(Encoding.ASCII.GetBytes("8BPS"), 0, 4); Big(s, 1, 2); Big(s, 0, 4); Big(s, 0, 2); Big(s, 3, 2); Big(s, (uint)h, 4); Big(s, (uint)w, 4); Big(s, 8, 2); Big(s, 3, 2);
      Big(s, 0, 4); Big(s, 0, 4); Big(s, 0, 4); Big(s, packed ? 1u : 0u, 2);
      int runs = (w + 127) / 128;
      if (packed) for (int k = 0; k < 3 * h; k++) Big(s, (uint)runs * 2, 2);
      foreach (byte v in new byte[] { c.R, c.G, c.B }) for (int y = 0; y < h; y++) {
        if (!packed) { for (int x = 0; x < w; x++) s.WriteByte(v); continue; }
        for (int left = w; left > 0; left -= 128) { int n = Math.Min(left, 128); s.WriteByte((byte)(1 - n)); s.WriteByte(v); }
      }
    }
  }
  // A picture with a red upper half and a blue lower half. `way` says how the camera was held.
  public static void Picture(string path, int w, int h, Color up, Color down, short way) {
    using (Bitmap b = new Bitmap(w, h, PixelFormat.Format24bppRgb)) {
      using (Graphics g = Graphics.FromImage(b)) { g.Clear(down); g.FillRectangle(new SolidBrush(up), 0, 0, w, h / 2); }
      if (way > 1) { PropertyItem p = (PropertyItem)System.Runtime.Serialization.FormatterServices.GetUninitializedObject(typeof(PropertyItem)); p.Id = 274; p.Type = 3; p.Len = 2; p.Value = BitConverter.GetBytes(way); b.SetPropertyItem(p); }
      b.Save(path, path.EndsWith("png") ? ImageFormat.Png : ImageFormat.Jpeg);
    }
  }
  public static void Tone(string path, int seconds) {
    using (BinaryWriter b = new BinaryWriter(File.Create(path))) {
      int n = 8000 * seconds; b.Write(Encoding.ASCII.GetBytes("RIFF")); b.Write(36 + n); b.Write(Encoding.ASCII.GetBytes("WAVEfmt ")); b.Write(16); b.Write((short)1); b.Write((short)1); b.Write(8000); b.Write(8000); b.Write((short)1); b.Write((short)8);
      b.Write(Encoding.ASCII.GetBytes("data")); b.Write(n); for (int i = 0; i < n; i++) b.Write((byte)128);
    }
  }
}
'@ -ReferencedAssemblies System.Drawing
[void][U]::SetProcessDpiAwarenessContext([IntPtr](-4))
$zero = [IntPtr]::Zero; $none = [NullString]::Value; $script:bad = 0
if ([U]::Idle() -lt 8000) { 'somebody is using the computer, try later'; return }
function Rest($ms) { $e = (Get-Date).AddMilliseconds($ms); while ((Get-Date) -lt $e) { [System.Windows.Forms.Application]::DoEvents(); Start-Sleep -Milliseconds 10 } }
function Check($what, $ok) { if ($ok) { "ok    $what" } else { "FAIL  $what"; $script:bad++ } }
function Until($test, $ms = 4000) { $e = (Get-Date).AddMilliseconds($ms); while ((Get-Date) -lt $e) { if (& $test) { return $true }; Rest 40 }; $false }
function Window($id) { $h = $zero; while (($h = [U]::FindWindowEx($zero, $h, 'BloodySmooth', $none)) -ne $zero) { $o = 0; [void][U]::GetWindowThreadProcessId($h, [ref]$o); if ($o -eq $id -and [U]::IsWindowVisible($h)) { return $h } }; $zero }
function Title { $s = New-Object Text.StringBuilder 600; [void][U]::GetWindowText($h, $s, 600); "$s" }
# A place in the window, in points.
function At($x, $y, $of = $h) { $p = New-Object System.Drawing.Point ([int]($x * $k)), ([int]($y * $k)); [void][U]::ClientToScreen($of, [ref]$p); $p }
function Go($p) { [void][U]::SetCursorPos($p.X, $p.Y); [U]::mouse_event(1, 1, 0, 0, $zero); Rest 50 }
function Over($p) { $o = 0; [void][U]::GetWindowThreadProcessId([U]::WindowFromPoint($p), [ref]$o); $script:mine -contains [int]$o }
function Press($x, $y, $down = 2, $up = 4) { $p = At $x $y; Go $p; if (-not (Over $p)) { Check "our window is at $x, $y" $false; return }; [U]::mouse_event($down, 0, 0, 0, $zero); Rest 40; [U]::mouse_event($up, 0, 0, 0, $zero); Rest 120 }
# Only folders are opened by a double click here, never a file, which would start another program.
function Twice($x, $y) { if (-not (Is 'Sub') -or -not (Is 'Target')) { throw 'a folder of the test is missing' } Press $x $y; [U]::mouse_event(2, 0, 0, 0, $zero); [U]::mouse_event(4, 0, 0, 0, $zero); Rest 350 }
# Drags from one place to another in small steps. `$then` runs before the button is let go.
function Drag($a, $b, $then) {
  Go $a; if (-not (Over $a)) { Check 'our window is where the drag starts' $false; return }
  [U]::mouse_event(2, 0, 0, 0, $zero); Rest 60
  foreach ($i in 1..12) { [void][U]::SetCursorPos($a.X + ($b.X - $a.X) * $i / 12, $a.Y + ($b.Y - $a.Y) * $i / 12); [U]::mouse_event(1, 0, 0, 0, $zero); Rest 25 }
  [U]::mouse_event(1, 1, 0, 0, $zero); Rest 150
  if ($then) { & $then }
  [U]::mouse_event(4, 0, 0, 0, $zero); Rest 350
}
function Key([int[]]$all) {
  if ([U]::GetForegroundWindow() -ne $h) { $w = [U]::GetForegroundWindow(); $o = 0; [void][U]::GetWindowThreadProcessId($w, [ref]$o); $c = New-Object Text.StringBuilder 80; [void][U]::GetClassName($w, $c, 80); Check "our window has the keyboard before key $all, not a $c of $(if ($mine -contains [int]$o) { 'ours' } else { 'another program' })" $false; return }
  # Delete and the arrows are told apart from those of the number pad, with which Windows lets go of Shift.
  foreach ($c in $all) { [U]::keybd_event($c, 0, [int]($c -ge 0x21 -and $c -le 0x2E), $zero); Rest 15 }
  for ($i = $all.Count - 1; $i -ge 0; $i--) { $c = $all[$i]; [U]::keybd_event($c, 0, 2 + [int]($c -ge 0x21 -and $c -le 0x2E), $zero); Rest 15 }
  Rest 180
}
function Name($s) { $e = [U]::FindWindowEx($h, $zero, 'Edit', $none); if ($e -eq $zero) { return $false }; [void][U]::SendMessageW($e, 0xC, $zero, $s); Rest 80; [void][U]::PostMessageW($e, 0x100, [IntPtr]13, $zero); Rest 250; $true }
# Chooses a line of the menu that opens at a place, or tells that there is no such line.
function Choose($x, $y, $text) {
  Press $x $y 8 16; $p = New-Object System.Drawing.Point
  if (-not (Until { [U]::Line([uint32]$mine[-1], $text, [ref]$p) } 1500)) { [U]::keybd_event(0x1B, 0, 0, $zero); [U]::keybd_event(0x1B, 0, 2, $zero); Rest 200; return $false }
  Go $p; [U]::mouse_event(2, 0, 0, 0, $zero); Rest 40; [U]::mouse_event(4, 0, 0, 0, $zero); Rest 200; $true
}
# Chooses a line of the menu that is open or is about to open.
function Pick($text) {
  $p = New-Object System.Drawing.Point
  if (-not (Until { [U]::Line([uint32]$mine[-1], $text, [ref]$p) } 1500)) { [U]::keybd_event(0x1B, 0, 0, $zero); [U]::keybd_event(0x1B, 0, 2, $zero); Rest 200; Check "the menu has $text" $false; return }
  Go $p; [U]::mouse_event(2, 0, 0, 0, $zero); Rest 40; [U]::mouse_event(4, 0, 0, 0, $zero); Rest 300
}
# The name of what is picked, read from the field for a new name, which is closed again.
function Called { Key 0x71; $e = [U]::FindWindowEx($h, $zero, 'Edit', $none); if ($e -eq $zero) { return '' }; $s = New-Object Text.StringBuilder 300; [void][U]::SendMessageW($e, 0xD, [IntPtr]300, $s); Key 0x1B; "$s" }
# Closes the menu of Windows, whose own window has the keyboard meanwhile.
function Leave { $o = 0; [void][U]::GetWindowThreadProcessId([U]::GetForegroundWindow(), [ref]$o); if ($mine -contains [int]$o) { [U]::keybd_event(0x1B, 0, 0, $zero); [U]::keybd_event(0x1B, 0, 2, $zero) }; Rest 400 }
function Real-Bin { @((New-Object -ComObject Shell.Application).NameSpace(10).Items()).Count }
# Puts something into the made-up bin, with the note that Windows would keep beside it.
function Discard($id, $was, $folder) {
  if ($folder) { [void](New-Item -ItemType Directory "$bin\`$R$id"); [IO.File]::WriteAllText("$bin\`$R$id\inside.txt", 'x') } else { [IO.File]::WriteAllText("$bin\`$R$id", $was) }
  $n = [Text.Encoding]::Unicode.GetBytes("$was`0"); $b = [byte[]](@([BitConverter]::GetBytes([long]2)) + @([BitConverter]::GetBytes([long]5000)) + @([BitConverter]::GetBytes((Get-Date).ToFileTime())) + @([BitConverter]::GetBytes([int]($n.Length / 2))) + @($n))
  [IO.File]::WriteAllBytes("$bin\`$I$id", $b)
}
function Bin-Has { @(Get-ChildItem -LiteralPath $bin -Force).Count }
# Types into the open text field without Enter.
function Fill($s) { $e = [U]::FindWindowEx($h, $zero, 'Edit', $none); if ($e -eq $zero) { return $false }; [void][U]::SendMessageW($e, 0xC, $zero, $s); Rest 200; $true }
# What would have been started as administrator so far, a line for each.
function Asked { if (Test-Path "$Work\admin.txt") { @(Get-Content "$Work\admin.txt" -Encoding UTF8) } else { @() } }
# The dialog of Windows that this program opened, or nothing.
function Dialog { $x = $zero; while (($x = [U]::FindWindowEx($zero, $x, $none, $none)) -ne $zero) { $o = 0; [void][U]::GetWindowThreadProcessId($x, [ref]$o); if ($mine -contains [int]$o -and [U]::IsWindowVisible($x) -and $x -ne $h) { $c = New-Object Text.StringBuilder 80; [void][U]::GetClassName($x, $c, 80); if ("$c" -notin 'BloodySmooth', '#32768', 'IME', 'MSCTFIME UI' -and "$c" -notlike 'tooltips*') { return $x } } }; $zero }
function Kept { (Get-Content "$Work\home\folders.txt" -ErrorAction SilentlyContinue | Where-Object { $_ -like 'all*' }) -like '*pane*' }
function Row($i) { 168 + 32 * $i + 16 }
function Shot($name) { Rest 150; $q = New-Object U+R; [void][U]::GetWindowRect($h, [ref]$q); $b = New-Object System.Drawing.Bitmap ($q.Rt - $q.L), ($q.B - $q.T); [System.Drawing.Graphics]::FromImage($b).CopyFromScreen($q.L, $q.T, 0, 0, $b.Size); $b.Save("$Dir\$name.png") }
function Pixel($x, $y) { $p = At $x $y; $b = New-Object System.Drawing.Bitmap 1, 1; [System.Drawing.Graphics]::FromImage($b).CopyFromScreen($p.X, $p.Y, 0, 0, $b.Size); $b.GetPixel(0, 0) }
function Like($x, $y, $c) { $q = Pixel $x $y; [math]::Abs($q.R - $c.R) + [math]::Abs($q.G - $c.G) + [math]::Abs($q.B - $c.B) -lt 40 }
function Is($path) { Test-Path -LiteralPath "$in\$path" }
function InBin { @((New-Object -ComObject Shell.Application).NameSpace(10).Items() | Where-Object { $_.ExtendedProperty('System.Recycle.DeletedFrom') -like "$Work*" }) }
function Start-Files($folder) {
  $q = Start-Process $Exe "--files `"$folder`"" -PassThru; $script:mine += $q.Id
  [void](Until { (Window $q.Id) -ne $zero }); $w = Window $q.Id
  # Above all others and at the top, so that the mouse meets nothing else, also no bar of ours at the bottom.
  [void][U]::SetWindowPos($w, [IntPtr](-1), 200, 0, [int](1015 * $k), [int](667 * $k), $(if ($mine.Count -eq 1) { 0x10 } else { 0x11 })); Rest 500; $w
}

$Work = "$env:TEMP\bloody-smooth-files"; $in = "$Work\in"
if (Test-Path $Work) { "$Work exists already; not started"; exit 1 }
$text = $null
if ($Part -eq 'undo') {
  $formats = @([Windows.Forms.Clipboard]::GetDataObject().GetFormats()); $text = [Windows.Forms.Clipboard]::GetText()
  if ($formats -and -not $text) { "the clipboard holds something other than text; not started"; exit 1 }
}
$env:BLOODY_SMOOTH_HOME = "$Work\home"; $env:BLOODY_SMOOTH_SILENT = '1'
[void](New-Item -ItemType Directory "$Work\home", "$in\Sub", "$in\Target"); "name=Ada`ntheme=$([int][bool]$Light)" | Set-Content "$Work\home\settings.txt" -Encoding ASCII
# The size that all places below are for: 1000 x 660 points without the frame. One made-up pinned folder and file, so that nobody's own are shown.
'1015 667 0' | Set-Content "$Work\home\window.txt" -Encoding ASCII; Set-Content "$Work\plan.txt" 'p'
"D`t1`t$in\Sub`nF`t1`t$Work\plan.txt" | Set-Content "$Work\pins.txt" -Encoding ASCII; $env:BLOODY_SMOOTH_TEST_PINS = "$Work\pins.txt"
# How much lower the side pane is with OneDrive.
$od = $(if ($env:OneDrive -and (Test-Path $env:OneDrive)) { 32 } else { 0 })
$red, $blue, $green, $gold = [System.Drawing.Color]::FromArgb(200, 40, 40), [System.Drawing.Color]::FromArgb(40, 60, 200), [System.Drawing.Color]::FromArgb(30, 150, 90), [System.Drawing.Color]::FromArgb(230, 180, 40)
$k = [System.Drawing.Graphics]::FromHwnd($zero).DpiX / 96
$old = [System.Windows.Forms.Cursor]::Position; $script:mine = @()
if ($Part -in 'zip', 'many') {
  [void](New-Item -ItemType Directory "$in\Sub\deep"); Set-Content "$in\Sub\deep\needle here.txt" 'found'; [IO.File]::WriteAllBytes("$in\Sub\half.bin", (New-Object byte[] 2000000)); [IO.File]::WriteAllBytes("$in\Sub\deep\more.bin", (New-Object byte[] 1145728))
  foreach ($n in 'a1.txt', 'a2.txt', 'a3.txt') { Set-Content "$in\$n" $n }; [U]::Picture("$in\pic.png", 600, 400, $red, $red, 1)
}
elseif ($Part -eq 'frame') { $env:BLOODY_SMOOTH_TEST_OPEN = "$Work\opened.txt"; Set-Content "$in\notes.txt" 'n' }
elseif ($Part -eq 'bin') {
  $bin = "$Work\bin"; [void](New-Item -ItemType Directory $bin); $env:BLOODY_SMOOTH_TEST_BIN = $bin; $whole = Real-Bin; Set-Content "$in\keep.txt" 'keep'
  Discard 'AAAA01.txt' "$in\alpha.txt"; Discard 'AAAA02.txt' "$in\lost\beta.txt"; Discard 'AAAA03' "$in\gamma folder" -folder $true; Discard 'AAAA04.txt' "$in\kappa.txt"; Discard 'AAAA05.txt' "$in\omega.txt"
}
elseif ($Part -eq 'far') {
  [void](New-Item -ItemType Directory "$Work\films\old", "$Work\empty"); Set-Content "$Work\films\one.txt" '1'; Set-Content "$Work\films\old\two.txt" '2'; Set-Content "$in\notes.txt" 'n'; Set-Content "$in\tool.exe" 'not a program'
  "ALPHA", "BETA!", "GAMMA?", "ALPHA\Films=$Work\films", "ALPHA\Empty=$Work\empty" | Set-Content "$Work\net.txt" -Encoding ASCII
  $env:BLOODY_SMOOTH_TEST_NET = "$Work\net.txt"; $env:BLOODY_SMOOTH_TEST_ADMIN = "$Work\admin.txt"
}
elseif ($Part -in 'undo', 'wipe', 'drag') { foreach ($n in 'a1.txt', 'a2.txt', 'a10.txt', 'keep.txt') { Set-Content "$in\$n" $n } }
else {
  Remove-Item "$in\Target"; $i = 0
  foreach ($c in $red, $blue, $green, $gold, $red, $green) { $i++; [U]::Picture("$in\p$i.png", 600, 400, $c, $c, 1) }
  [U]::Picture("$in\q1 turned.jpg", 900, 600, $red, $blue, 6)
  [U]::Photoshop("$in\r1.psd", 1500, 700, $gold, $true); [U]::Photoshop("$in\r2.psd", 300, 200, $green, $false)
  [U]::Tone("$in\s1.wav", 6); [U]::Film("$in\t1.avi", 320, 180, 60, $blue)
  if ($Part -eq 'views') {
    # p2 is from yesterday and p3 from long ago
    (Get-Item "$in\p2.png").LastWriteTime = (Get-Date).Date.AddHours(-3); (Get-Item "$in\p3.png").LastWriteTime = (Get-Date).AddYears(-3)
    Set-Content "$in\w hidden.txt" 'w'; (Get-Item "$in\w hidden.txt").Attributes = 'Hidden'; Set-Content "$in\x protected.txt" 'x'; (Get-Item "$in\x protected.txt").Attributes = 'Hidden, System'
  }
  1..200 | ForEach-Object { "Line $_ of the sample text" } | Set-Content "$in\u1.txt"; [IO.File]::WriteAllBytes("$in\v1.bin", [byte[]](1, 0, 2, 0, 3))
}
try {
  $h = Start-Files $in
  if ($Part -eq 'wipe') {
    # Rows: Sub, Target, a1, a2, a10, keep. Only these files of the test are deleted for good.
    $had = (InBin).Count
    Press 300 (Row 2); Key 0x10, 0x2E; Rest 400; Shot 'wipe-asks'; Check 'Shift+Delete asks first' (Is 'a1.txt'); Key 0x1B; Rest 400; Check 'Escape keeps the file' (Is 'a1.txt')
    Key 0x10, 0x2E; Rest 300; Key 0x0D; Check 'Enter deletes it' (Until { -not (Is 'a1.txt') }); Rest 1200; Check 'past the Recycle Bin' ((InBin).Count -eq $had)
    Press 300 (Row 0); Set-Content "$in\Sub\inner.txt" 'i'; Key 0x10, 0x2E; Rest 300; Key 0x0D; Check 'a folder with something in it, too' (Until { -not (Is 'Sub') }); Rest 1200; Check 'which is not in the bin either' ((InBin).Count -eq $had)
    Key 0x11, 0x5A; Rest 600; Check 'there is nothing to undo' (-not (Is 'Sub') -and -not (Is 'a1.txt'))
    # Rows: Target, a2, a10, keep. The whole menu of Windows, with what other programs have added to it.
    Press 300 (Row 1); Press 300 (Row 1) 8 16; Pick 'Menu of Windows'; $q = New-Object System.Drawing.Point
    $c = [Diagnostics.Stopwatch]::StartNew(); Check 'which opens' (Until { [U]::Line($mine[0], 'P&roperties', [ref]$q) } 8000); "after $($c.ElapsedMilliseconds) ms"; Check 'with an entry of a Store app' ([U]::Line($mine[0], 'Edit in Notepad', [ref]$q)); Rest 300; Shot 'wipe-windows'
    Pick 'Create &shortcut'; Check 'an entry of it does its work' (Until { @(Get-ChildItem $in -Filter '*.lnk').Count -eq 1 }); Rest 800
    [U]::keybd_event(0x10, 0, 0, $zero); Press 300 (Row 1) 8 16; [U]::keybd_event(0x10, 0, 2, $zero); Check 'Shift and the right button lead there at once' (Until { [U]::Line($mine[0], 'P&roperties', [ref]$q) } 8000); Leave; Check 'Escape closes it' (-not [U]::Line($mine[0], 'P&roperties', [ref]$q))
    Press 300 500; [U]::keybd_event(0x10, 0, 0, $zero); Press 300 500 8 16; [U]::keybd_event(0x10, 0, 2, $zero); Check 'the folder itself has one' (Until { [U]::Line($mine[0], 'P&roperties', [ref]$q) } 8000); Shot 'wipe-folder'; Leave
    "memory: $([math]::Round((Get-Process -Id $mine[0]).PrivateMemorySize64 / 1MB, 1)) MB"
  }
  if ($Part -eq 'undo') {
    # Rows: Sub, Target, a1, a2, a10, keep
    Press 300 (Row 2); Key 0x11, 0x43; Twice 300 (Row 0); Check 'a double click opens a folder' (Until { (Title) -like '*\in\Sub' })
    Key 0x11, 0x56; Check 'pasted' (Until { Is 'Sub\a1.txt' }); Rest 400
    Key 0x11, 0x5A; Check 'undoing a copy takes it away' ((Until { -not (Is 'Sub\a1.txt') }) -and (Is 'a1.txt')); Rest 400
    Key 0x11, 0x59; Check 'doing it again brings it back' (Until { Is 'Sub\a1.txt' }); Rest 400
    Key 0x08; Check 'back' (Until { (Title) -like '*\in' }); Rest 200
    Press 300 (Row 2); Key 0x71; Check 'a new name can be typed' (Name 'other.txt'); Check 'renamed' (Until { Is 'other.txt' }); Rest 400
    Key 0x11, 0x5A; Check 'undoing a new name' (Until { (Is 'a1.txt') -and -not (Is 'other.txt') }); Rest 400
    # Several at once, one of them a folder with something in it
    Press 300 (Row 0); [U]::keybd_event(0x10, 0, 0, $zero); Press 300 (Row 3); [U]::keybd_event(0x10, 0, 2, $zero); Rest 100
    $c = [Diagnostics.Stopwatch]::StartNew(); Key 0x2E; Check 'four deleted' (Until { @(Get-ChildItem $in).Count -eq 2 } 15000); "after $($c.ElapsedMilliseconds) ms"; Rest 1500; Check 'they are in the Recycle Bin' ((InBin).Count -ge 4)
    Shot 'undo-deleted'; $had = (InBin).Count
    Key 0x11, 0x5A; Check 'undoing it brings all back' (Until { @(Get-ChildItem $in).Count -eq 6 }); Rest 400
    Check 'with what is in them' ((Is 'Sub\a1.txt') -and (Get-Content "$in\a2.txt") -eq 'a2.txt'); Check 'and nothing stays behind in the bin' ((InBin).Count -eq $had - 4)
    Shot 'undo-back'
    Key 0x11, 0x59; Check 'deleted again' (Until { @(Get-ChildItem $in).Count -eq 2 }); Rest 400
    Key 0x11, 0x10, 0x5A; Rest 300; Check 'there is nothing more to do again' (@(Get-ChildItem $in).Count -eq 2)
    Key 0x11, 0x5A; Check 'and back again' (Until { @(Get-ChildItem $in).Count -eq 6 }); Rest 400
    Key 0x11, 0x10, 0x4E; Check 'a new folder' ((Until { Is 'New folder' }) -and (Name 'Made here') -and (Until { Is 'Made here' })); Rest 400
    Key 0x11, 0x5A; Check 'its name is undone first' (Until { Is 'New folder' }); Rest 400
    Key 0x11, 0x5A; Check 'then the folder' (Until { -not (Is 'New folder') }); Rest 900
    # Pressed again before Windows is done with the first one
    Press 300 (Row 2); Key 0x71; [void](Name 'one.txt'); [void](Until { Is 'one.txt' }); Rest 700; Key 0x71; [void](Name 'two.txt'); [void](Until { Is 'two.txt' }); Rest 700
    Key 0x11, 0x5A; Key 0x11, 0x5A; Check 'two at once are undone one after the other' (Until { Is 'a1.txt' }); Rest 700
    Press 300 (Row 2); Key 0x11, 0x58; Twice 300 (Row 1); Key 0x11, 0x56; Check 'cut and pasted' (Until { (Is 'Target\a1.txt') -and -not (Is 'a1.txt') }); Rest 400
    Key 0x11, 0x5A; Check 'undoing a move' (Until { (Is 'a1.txt') -and -not (Is 'Target\a1.txt') })
    # A file that somebody else took away meanwhile
    Key 0x11, 0x59; [void](Until { Is 'Target\a1.txt' }); Rest 400; Remove-Item "$in\Target\a1.txt"; Rest 500
    Key 0x11, 0x5A; Rest 900; Shot 'undo-partly'; Check 'the window still answers' ((Title) -like '*\in\Target')
    # A copy that takes a while says how far it is, and Escape stops it. Rows of Target after that: none
    $s = [IO.File]::Create("$in\Sub\big.bin"); $s.SetLength(3GB); $s.Close(); Key 0x08; Twice 300 (Row 0); [void](Until { (Title) -like '*\Sub' }); Rest 200
    Press 300 (Row 1); Key 0x11, 0x43; Key 0x08; Twice 300 (Row 1); [void](Until { (Title) -like '*\Target' }); Key 0x11, 0x56; Rest 350; Shot 'undo-progress'
    $there = Is 'Target\big.bin'; Key 0x1B; Rest 1200; Check 'Escape stops a long copy' ($there -and -not (Is 'Target\big.bin')); Shot 'undo-stopped'
  }
  if ($Part -eq 'drag') {
    Drag (At 300 (Row 2)) (At 300 (Row 0)) { Shot 'drag-over' }
    Check 'dragging onto a folder moves' (Until { (Is 'Sub\a1.txt') -and -not (Is 'a1.txt') }); Rest 400
    Key 0x11, 0x5A; Check 'undoing that' (Until { (Is 'a1.txt') -and -not (Is 'Sub\a1.txt') }); Rest 400
    Drag (At 300 (Row 2)) (At 300 (Row 0)) { [U]::keybd_event(0x11, 0, 0, $zero); Rest 200 }; [U]::keybd_event(0x11, 0, 2, $zero)
    Check 'with Ctrl it copies' (Until { (Is 'Sub\a1.txt') -and (Is 'a1.txt') }); Rest 400
    Drag (At 300 (Row 3)) (At 300 (Row 0)) { [U]::keybd_event(0x1B, 0, 0, $zero); Rest 40; [U]::keybd_event(0x1B, 0, 2, $zero); Rest 200 }
    Rest 400; Check 'Escape gives it up' ((Is 'a2.txt') -and -not (Is 'Sub\a2.txt'))
    Drag (At 300 (Row 3)) (At 500 500); Rest 400; Check 'dropping it where it is changes nothing' (@(Get-ChildItem $in).Count -eq 6)
    Drag (At 300 (Row 0)) (At 300 (Row 0)); Check 'a folder does not go into itself' (Is 'Sub\a1.txt')
    # A frame around the last three rows, from the empty place below them
    Drag (At 500 480) (At 300 (Row 3)) { Shot 'drag-frame' }; Rest 200
    Drag (At 300 (Row 4)) (At 300 (Row 1)); Check 'all that the frame picked goes along' (Until { (Is 'Target\a2.txt') -and (Is 'Target\a10.txt') -and (Is 'Target\keep.txt') }); Rest 500
    Key 0x11, 0x5A; Check 'and comes back together' (Until { @(Get-ChildItem $in -File).Count -eq 4 }); Rest 400
    # A press on one of several picked rows leaves only that one
    Press 300 (Row 2); [U]::keybd_event(0x10, 0, 0, $zero); Press 300 (Row 4); [U]::keybd_event(0x10, 0, 2, $zero); Press 300 (Row 3); $c = [Diagnostics.Stopwatch]::StartNew(); Key 0x2E
    Check 'a click among picked rows picks one' ((Until { -not (Is 'a2.txt') } 15000) -and (Is 'a1.txt') -and (Is 'a10.txt')); "deleted after $($c.ElapsedMilliseconds) ms"; Rest 400; Key 0x11, 0x5A; [void](Until { Is 'a2.txt' }); Rest 400
    # A tab that files rest on opens
    Press 272 25; Check 'a second tab' (Until { (Title) -eq $env:USERPROFILE }); Press 735 64; Check 'at the target' ((Name "$in\Target") -and (Until { (Title) -like '*\Target' }))
    Press 100 25; [void](Until { (Title) -like '*\in' }); Rest 200
    $script:first = At 300 (Row 3); $script:tab = At 330 25
    Go $first; [U]::mouse_event(2, 0, 0, 0, $zero); Rest 60; foreach ($i in 1..12) { [void][U]::SetCursorPos($first.X + ($tab.X - $first.X) * $i / 12, $first.Y + ($tab.Y - $first.Y) * $i / 12); [U]::mouse_event(1, 0, 0, 0, $zero); Rest 25 }
    foreach ($i in 1..12) { [U]::mouse_event(1, ($i % 2) * 2 - 1, 0, 0, $zero); Rest 100 }; Check 'resting on a tab opens it' ((Title) -like '*\Target'); Go (At 500 400); Rest 100; [U]::mouse_event(4, 0, 0, 0, $zero)
    Check 'and the files can be dropped there' (Until { (Is 'Target\a2.txt') -and -not (Is 'a2.txt') }); Rest 400
    # Another window of ours, and one of another program
    Press 100 25; Rest 300; $g = Start-Files "$in\Target"; $q = New-Object U+R; [void][U]::GetWindowRect($h, [ref]$q)
    [void][U]::SetWindowPos($h, [IntPtr](-1), 0, 0, 0, 0, 0x11); [void][U]::SetWindowPos($g, [IntPtr](-1), [int](760 * $k), 0, 0, 0, 0x11); [void][U]::SetWindowPos($h, [IntPtr](-1), 0, 0, [int](740 * $k), $q.B - $q.T, 0x10); Rest 300
    Drag (At 300 (Row 2)) (At 450 420 $g); Check 'into another window' (Until { (Is 'Target\a1.txt') -and -not (Is 'a1.txt') }); Rest 300
    $f = New-Object System.Windows.Forms.Form; $f.FormBorderStyle = 'None'; $f.StartPosition = 'Manual'; $f.ShowInTaskbar = $false; $f.TopMost = $true; $f.AllowDrop = $true; $f.BackColor = 'SteelBlue'
    $a = At 450 300 $g; $f.Bounds = New-Object System.Drawing.Rectangle $a.X, $a.Y, 200, 200; $script:got = $null
    $f.add_DragEnter({ $_.Effect = 'Copy' }); $f.add_DragDrop({ $script:got = $_.Data.GetData('FileDrop') }); $f.Show(); Rest 300
    Drag (At 300 (Row 2)) (New-Object System.Drawing.Point ($a.X + 100), ($a.Y + 100)); Check 'another program gets the file' ("$got" -eq "$in\a10.txt"); Check 'and it stays' (Is 'a10.txt')
    # From another program, which would have to delete the file if it was told that it was moved
    [void](New-Item -ItemType Directory "$Work\out"); Set-Content "$Work\out\guest.txt" 'guest'; $script:said = $null
    $to = At 500 400; $from = New-Object System.Drawing.Point ($a.X + 100), ($a.Y + 100);
    $f.add_MouseDown({ $d = New-Object System.Windows.Forms.DataObject; $l = New-Object System.Collections.Specialized.StringCollection; [void]$l.Add("$Work\out\guest.txt"); $d.SetFileDropList($l); [U]::Carry($from.X, $from.Y, $to.X, $to.Y); $script:said = $f.DoDragDrop($d, 'Copy, Move') })
    Go $from; [U]::mouse_event(2, 0, 0, 0, $zero); Rest 1600
    Check 'a file from another program is taken in' (Until { (Is 'guest.txt') -and -not (Test-Path "$Work\out\guest.txt") }); Check "and that program is not told to delete it ($said)" ("$said" -eq 'None'); $f.Close()
    # Onto the Recycle Bin in the side pane. Beside it are folders of the user, so the drag is given up unless that row is the one it would go to.
    Set-Content "$in\to the bin.txt" 'x'; Rest 700; Key 0x24; $n = @(Get-ChildItem $in | Sort-Object { -not $_.PSIsContainer }, Name).Name; $i = [array]::IndexOf($n, 'to the bin.txt')
    $y = 241 + $od; $plain = Pixel 12 $y; $had = @(InBin).Count; $script:right = $false
    Drag (At 300 (Row $i)) (At 100 $y) { $q = Pixel 12 $y; $script:right = $q.ToArgb() -ne $plain.ToArgb(); Shot 'drag-bin'; if (-not $script:right) { [U]::keybd_event(0x1B, 0, 0, $zero); [U]::keybd_event(0x1B, 0, 2, $zero); Rest 200 } }
    $c = [Diagnostics.Stopwatch]::StartNew(); $gone = Until { -not (Is 'to the bin.txt') } 15000; "aim right: $script:right, gone: $gone after $($c.ElapsedMilliseconds) ms"; Check 'the Recycle Bin takes files that are dropped on it' ($script:right -and $gone -and (Until { @(InBin).Count -eq $had + 1 })); Rest 500; Key 0x11, 0x5A; Check 'and undoing brings the file back' (Until { Is 'to the bin.txt' }); Rest 400
  }
  if ($Part -eq 'zip') {
    # Rows: Sub, Target, a1, a2, a3, pic
    Rest 300; Shot 'zip-sizes'
    Press 300 (Row 0); Press 300 (Row 2) ; Press 300 (Row 0)
    [U]::keybd_event(0x11, 0, 0, $zero); Press 300 (Row 2); Press 300 (Row 5); [U]::keybd_event(0x11, 0, 2, $zero); Rest 100
    Check 'the menu packs' (Choose 300 (Row 5) 'Pack into'); Check 'an archive with the name of the folder' (Until { Is 'in.zip' }); Rest 600; Shot 'zip-packed'
    # in.zip is between a3 and pic
    Key 0x0D; Check 'Enter opens the archive like a folder' (Until { (Title) -like '*\in\in.zip' }); Rest 300; Shot 'zip-inside'
    Press 300 (Row 0); Key 0x0D; Check 'and a folder in it' (Until { (Title) -like '*\in.zip\Sub' }); Rest 200; Shot 'zip-deeper'
    Key 0x2E; Key 0x71; Rest 200; Check 'nothing can be renamed in it' ([U]::FindWindowEx($h, $zero, 'Edit', $none) -eq $zero)
    Key 0x08; Check 'back' (Until { (Title) -like '*\in\in.zip' }); Rest 200
    # In the archive: Sub, a1, pic
    Press 300 (Row 2); Key 0x20; Check 'a picture in the archive can be looked at' (Until { Like 500 330 $red }); Shot 'zip-look'; Key 0x1B; Rest 200
    Check 'the menu unpacks what is selected' (Choose 300 (Row 1) 'Unpack what'); Check 'one file in a folder of its own' (Until { Is 'in\a1.txt' }); Check 'and only that one' (-not (Is 'in\pic.png') -and -not (Is 'in\Sub')); Rest 500
    Key 0x11, 0x5A; Check 'unpacking can be undone' (Until { -not (Is 'in') }); Rest 500
    Drag (At 300 (Row 1)) (At 500 500); Rest 300; Check 'nothing can be dropped into an archive' (@(Get-ChildItem $in).Count -eq 7)
    Press 272 25; [void](Until { (Title) -eq $env:USERPROFILE }); Press 735 64; Check 'a second tab' ((Name "$in\Target") -and (Until { (Title) -like '*\Target' })); Press 100 25; [void](Until { (Title) -like '*\in.zip' }); Rest 200
    $script:first = At 300 (Row 1); $script:tab = At 330 25
    Go $first; [U]::mouse_event(2, 0, 0, 0, $zero); Rest 60; foreach ($i in 1..12) { [void][U]::SetCursorPos($first.X + ($tab.X - $first.X) * $i / 12, $first.Y + ($tab.Y - $first.Y) * $i / 12); [U]::mouse_event(1, 0, 0, 0, $zero); Rest 25 }
    foreach ($i in 1..12) { [U]::mouse_event(1, ($i % 2) * 2 - 1, 0, 0, $zero); Rest 100 }; Go (At 500 400); Rest 100; [U]::mouse_event(4, 0, 0, 0, $zero)
    Check 'a file can be dragged out of the archive' (Until { (Is 'Target\a1.txt') -and (Get-Content "$in\Target\a1.txt") -eq 'a1.txt' }); Rest 500
    Press 100 25; Rest 300; Key 0x08; [void](Until { (Title) -like '*\in' }); Rest 300
    Check 'the menu unpacks an archive' (Choose 300 (Row 5) 'Unpack'); Check 'all of it is there' (Until { (Is 'in\pic.png') -and (Is 'in\a1.txt') -and (Is 'in\Sub\deep\needle here.txt') }); Rest 600; Shot 'zip-unpacked'
    Check 'and the same as before' ((Get-FileHash "$in\in\pic.png").Hash -eq (Get-FileHash "$in\pic.png").Hash -and (Get-FileHash "$in\in\Sub\half.bin").Hash -eq (Get-FileHash "$in\Sub\half.bin").Hash)
    # A large one says how far it is, and Escape stops it
    $s = [IO.File]::Create("$in\Target\big.bin"); $s.SetLength(3GB); $s.Close(); Rest 400; Press 300 (Row 1); Rest 200
    if ((Is 'in') -and (Title) -like '*\in') { Press 300 (Row 2) }
    Check 'packing something large' (Choose 300 (Row 2) 'Pack into'); Rest 700; Shot 'zip-progress'; $there = Is 'Target.zip'; Key 0x1B; Rest 900; Check 'Escape stops it and leaves nothing behind' ($there -and -not (Is 'Target.zip')); Shot 'zip-stopped'
    "memory: $([math]::Round((Get-Process -Id $mine[-1]).PrivateMemorySize64 / 1MB, 1)) MB"
  }
  if ($Part -eq 'many') {
    # Rows: Sub, Target, a1, a2, a3, pic
    Press 300 (Row 2); [U]::keybd_event(0x10, 0, 0, $zero); Press 300 (Row 4); [U]::keybd_event(0x10, 0, 2, $zero); Key 0x71; Check 'F2 on three files opens the card' (Fill 'Trip ##'); Shot 'many-card'
    Check 'Enter renames them' ((Name 'Trip ##') -and (Until { (Is 'Trip 01.txt') -and (Is 'Trip 02.txt') -and (Is 'Trip 03.txt') -and -not (Is 'a1.txt') })); Rest 600
    Check 'in the order of the list' ((Get-Content "$in\Trip 01.txt") -eq 'a1.txt' -and (Get-Content "$in\Trip 03.txt") -eq 'a3.txt')
    Key 0x11, 0x5A; Check 'one Ctrl+Z brings all names back' (Until { (Is 'a1.txt') -and (Is 'a2.txt') -and (Is 'a3.txt') -and -not (Is 'Trip 01.txt') }); Rest 600
    # Each takes the name of the next one: a2, a3, a4. Tab goes to the other fields.
    Press 300 (Row 2); [U]::keybd_event(0x10, 0, 0, $zero); Press 300 (Row 3); [U]::keybd_event(0x10, 0, 2, $zero); Key 0x71; [void](Fill 'a3'); Shot 'many-wrong'; Check 'a name that is taken is refused' ((Name 'pic#') -and $true); Rest 300
    Check 'other names are fine' (Until { (Is 'pic1.txt') -and (Is 'pic2.txt') }); Rest 500; Key 0x11, 0x5A; [void](Until { Is 'a1.txt' }); Rest 600
    Press 300 (Row 2); [U]::keybd_event(0x10, 0, 0, $zero); Press 300 (Row 4); [U]::keybd_event(0x10, 0, 2, $zero); Key 0x71; Key 0x09; [void](Fill 'A'); Key 0x09; [void](Fill 'b '); Shot 'many-replace'; Key 0x0D
    Check 'a part of the names is replaced' (Until { (Is 'b 1.txt') -and (Is 'b 2.txt') -and (Is 'b 3.txt') }); Rest 500; Key 0x11, 0x5A; [void](Until { Is 'a1.txt' }); Rest 600
    Press 300 (Row 2); [U]::keybd_event(0x10, 0, 0, $zero); Press 300 (Row 4); [U]::keybd_event(0x10, 0, 2, $zero); Key 0x71; Rest 200; Key 0x1B; Rest 200; Check 'Escape closes the card' ([U]::FindWindowEx($h, $zero, 'Edit', $none) -eq $zero -and (Is 'a1.txt'))
    # The search goes further down
    Key 0x11, 0x46; Check 'Ctrl+F opens the field' (Fill 'needle'); Rest 500; Shot 'many-found'
    Check 'what is found can be renamed where it is' ((Name 'needle') -and $true); Press 300 (Row 0); Key 0x71; Check 'its name is there without the folder' ((Name 'needle two.txt') -and (Until { Is 'Sub\deep\needle two.txt' })); Rest 900; Shot 'many-found-renamed'
    Check 'it can be shown in its folder' ((Choose 300 (Row 0) 'Show in its') -and (Until { (Title) -like '*\Sub\deep' })); Rest 300; Shot 'many-shown'
    Key 0x08; Rest 300; Shot 'many-sizes'
  }
  if ($Part -eq 'tiles') {
    # Tiles are 132 x 142 points from 242, 141 on: Sub, p1 to p6, and the rest
    Check 'a folder of pictures opens as tiles' ((Until { Like (242 + 132 + 66) (141 + 56) $red }) -and (Like (242 + 264 + 66) 197 $blue)); Shot 'tiles'
    Check 'a file without a thumbnail shows its icon' (Until { Like (242 + 3 * 132 + 66) (141 + 2 * 142 + 60) ([System.Drawing.Color]::FromArgb(250, 250, 250)) })
    Press (242 + 132 + 66) 197; Key 0x27; Key 0x28; Shot 'tiles-keys'; Key 0x24; Key 0x27
    Key 0x71; Check 'a tile can be renamed' ((Name 'p1 new.png') -and (Until { Is 'p1 new.png' })); Rest 500; Key 0x11, 0x5A; [void](Until { Is 'p1.png' }); Rest 500
    Drag (At (242 + 132 + 66) 197) (At (242 + 66) 197) { Shot 'tiles-drag' }; Check 'a tile can be dragged onto a folder' (Until { Is 'Sub\p1.png' }); Rest 400; Key 0x11, 0x5A; Check 'and back' (Until { Is 'p1.png' }); Rest 500
    Press 476 112; Pick 'Details'; Check 'the button shows the list' (-not (Like (242 + 132 + 66) 197 $red)); Shot 'tiles-list'
    [void][U]::PostMessageW($h, 0x10, $zero, $zero); Rest 700; $h = Start-Files $in; Check 'a new window remembers that' (-not (Like (242 + 132 + 66) 197 $red))
    Key 0x11, 0x10, 0x32; Check 'Ctrl+Shift+2 brings the tiles back' (Until { Like (242 + 132 + 66) 197 $red })
    "memory: $([math]::Round((Get-Process -Id $mine[-1]).PrivateMemorySize64 / 1MB, 1)) MB"
  }
  if ($Part -eq 'views') {
    # Sub, p1 to p6, q1, r1, r2, s1, t1, u1, v1
    [void](Until { Like (242 + 132 + 66) 197 $red }); Key 0x11, 0x10, 0x31
    Check 'extra large pictures' ((Until { Like (242 + 236 + 40) (141 + 108) $red }) -and (Until { Like (242 + 472 + 40) (141 + 108) $blue })); Shot 'views-extra'
    Key 0x11, 0x10, 0x33; Check 'medium pictures' ((Until { Like (242 + 108 + 54) (141 + 38) $red }) -and (Until { Like (242 + 216 + 54) (141 + 38) $blue })); Shot 'views-medium'
    Key 0x11, 0x10, 0x34; Rest 300; Check 'small ones have no pictures' (-not (Like (242 + 108 + 54) (141 + 38) $red)); Press (242 + 236 + 100) (141 + 6 + 16); Check 'and a click finds the right one' ((Called) -eq 'p1.png'); Shot 'views-small'
    Key 0x28; Check 'down goes to the one below' ((Called) -eq 'p4.png')
    Key 0x11, 0x10, 0x33; Press 380 112; Rest 300; Shot 'views-menu'; Pick 'Group by date'; Key 0x24
    # Today has two lines, then come yesterday and long ago with one each
    Check 'in groups by date' ((Until { Like (242 + 54) (141 + 36 + 212 + 36 + 38) $blue }) -and (Until { Like (242 + 54) (141 + 36 + 212 + 36 + 106 + 36 + 38) $green })); Shot 'views-groups'
    Press (242 + 54) (141 + 36 + 212 + 36 + 38); Check 'a click in a group' ((Called) -eq 'p2.png'); Key 0x28; Check 'down goes to the next group' ((Called) -eq 'p3.png'); Key 0x26; Key 0x26; Check 'and up into the last line of the one before' ((Called) -ne 'p2.png')
    [void][U]::PostMessageW($h, 0x10, $zero, $zero); Rest 700; $h = Start-Files $in; Check 'a new window has the same view and groups' (Until { Like (242 + 54) (141 + 36 + 212 + 36 + 38) $blue })
    Press 380 112; Pick 'Group by type'; Rest 300; Shot 'views-types'; Press 380 112; Pick 'Group by type'
    Key 0x11, 0x10, 0x36; Key 0x23; Check 'hidden items are not there' ((Called) -eq 'v1.bin')
    Press 476 112; Pick 'Hidden items'; Rest 400; Key 0x23; Check 'then they are' ((Called) -eq 'w hidden.txt'); Shot 'views-hidden'
    Press 476 112; Pick 'Protected files'; Rest 400; Key 0x23; Check 'and those that Windows protects' ((Called) -eq 'x protected.txt'); Press 476 112; Pick 'Hidden items'; Rest 400; Key 0x23; Check 'and gone again' ((Called) -eq 'v1.bin')
    Press 476 112; Pick 'Less space'; Press 300 (168 + 24 * 5 + 12); Check 'closer lines' ((Called) -eq 'p5.png'); Shot 'views-compact'
    Press 380 112; Pick 'Sort by size'; Key 0x24; Key 0x28; $a = Called; Press 380 112; Pick 'Largest or last'; Key 0x24; Key 0x28; $b = Called; Check "sorting from the menu ($a, $b)" ($a -ne $b -and (Get-Item "$in\$a").Length -le (Get-Item "$in\$b").Length)
    "memory: $([math]::Round((Get-Process -Id $mine[-1]).PrivateMemorySize64 / 1MB, 1)) MB"
  }
  if ($Part -eq 'bin') {
    Key 0x11, 0x4C; Check 'the bin opens by its name' ((Name 'recycle bin') -and (Until { (Title) -like 'Recycle Bin*' })); Rest 300; Shot 'bin-1-full'
    # Rows: gamma folder, alpha, beta, kappa, omega
    Twice 300 (Row 1); Rest 300; Check 'nothing opens in the bin' ((Title) -like 'Recycle Bin*'); Shot 'bin-2-note'
    Press 300 (Row 1); Key 0x71; Check 'nothing gets a new name there' ([U]::FindWindowEx($h, $zero, 'Edit', $none) -eq $zero)
    Check 'the menu puts one back' ((Choose 300 (Row 1) 'Restore') -and (Until { Is 'alpha.txt' })); Check 'with its note gone' (Until { (Bin-Has) -eq 8 }); Rest 500
    # Rows: gamma folder, beta, kappa, omega
    Press 300 (Row 2); Key 0x2E; Rest 300; Shot 'bin-3-question'; $ask = [System.Drawing.Color]::FromArgb(194, 64, 56); Check 'Delete asks first' (Like 540 376 $ask); Key 0x1B; Rest 300; Check 'Escape deletes nothing' ((Bin-Has) -eq 8 -and -not (Like 540 376 $ask))
    Key 0x2E; Rest 200; Press 471 381; Rest 500; Check 'nor does Cancel' ((Bin-Has) -eq 8 -and -not (Like 540 376 $ask)); Key 0x2E; Rest 200; Press 616 381; Check 'the button deletes it for good' (Until { (Bin-Has) -eq 6 }); Check 'and not the others' ((Test-Path -LiteralPath "$bin\`$RAAAA02.txt") -and (Test-Path -LiteralPath "$bin\`$RAAAA05.txt")); Rest 500
    Discard 'AAAA06.txt' "$in\zeta.txt"; Rest 700; Press 300 (Row 3); Check 'what comes in meanwhile is there' ((Choose 300 (Row 3) 'Restore') -and (Until { Is 'zeta.txt' })); Rest 500
    Press 300 600; Press 60 112; Check 'the button puts all back, also into folders that were gone' ((Until { (Is 'gamma folder\inside.txt') -and (Is 'lost\beta.txt') -and (Is 'omega.txt') }) -and (Until { (Bin-Has) -eq 0 })); Rest 500; Shot 'bin-4-empty'
    Key 0x11, 0x5A; Check 'undoing that leaves nothing half done' (Until { -not (Is 'omega.txt') -and -not (Is 'lost\beta.txt') }); Rest 900; Key 0x11, 0x59; Check 'and back once more' (Until { (Is 'omega.txt') -and (Is 'lost\beta.txt') }); Rest 500
    1..40 | ForEach-Object { Discard "B$_.txt" "$in\many $_.txt" }; Rest 900; Shot 'bin-5-many'
    Check 'emptying asks first' ((Choose 300 (Row 3) 'Empty') -and (Bin-Has) -eq 80); Rest 300; Shot 'bin-6-empty-question'; Discard 'CCCC01.txt' "$in\late.txt"; Rest 600; Key 0x0D; Check 'then all of it is gone but what came later' (Until { (Bin-Has) -eq 2 }); Rest 600
    Check 'files elsewhere are untouched' ((Is 'keep.txt') -and (Is 'alpha.txt') -and (Is 'zeta.txt')); Check "the real bin was left alone" ((Real-Bin) -eq $whole)
    "memory: $([math]::Round((Get-Process -Id $mine[-1]).PrivateMemorySize64 / 1MB, 1)) MB"
  }
  if ($Part -eq 'pane') {
    # Rows: Sub, p1 red, p2 blue, p3 green, p4 gold, p5 red, p6 green, q1, r1, r2, s1, t1, u1, v1. The preview has its middle at 850, 211.
    Press 950 112; Check 'the button opens the pane, and that is kept' (Until { Kept }); Shot 'pane-1-folder'
    Key 0x11, 0x10, 0x36; Press 300 (Row 1); Check 'a picture is shown' (Until { Like 850 211 $red }); Rest 300; Shot 'pane-2-picture'
    Key 0x28; Check 'and the next one' (Until { Like 850 211 $blue }); Press 850 520; Rest 200; Check 'a click in the pane keeps what is picked' (Like 850 211 $blue)
    Press 760 602; Check 'the button opens the properties' (Until { (Dialog) -ne $zero } 6000); $d = Dialog; if ($d -ne $zero) { [void][U]::PostMessageW($d, 0x10, $zero, $zero); Check 'which close again' (Until { (Dialog) -eq $zero }) }; Rest 300
    Press 300 (Row 0); Rest 400; Shot 'pane-3-subfolder'; Check 'and the picture is gone' (-not (Like 850 211 $blue))
    $e = 0; foreach ($n in 'u1.txt', 'a file with quite a long name that needs more than one line.txt') { if ($e) { Set-Content "$in\$n" 'x'; Rest 900 }; $e++ }; Key 0x24; Key 0x28; Rest 300; Shot 'pane-4-long'
    Key 0x11, 0x41; Rest 300; Shot 'pane-5-all'
    $q = New-Object U+R; [void][U]::GetWindowRect($h, [ref]$q); Press 300 (Row 2); [void](Until { Like 850 211 $red })
    [void][U]::SetWindowPos($h, [IntPtr](-1), 0, 0, [int](760 * $k), $q.B - $q.T, 0x12); Rest 400; Shot 'pane-6-narrow'; [void][U]::SetWindowPos($h, [IntPtr](-1), 0, 0, $q.Rt - $q.L, $q.B - $q.T, 0x12); Rest 400; Check 'it comes back with the room for it' (Until { Like 850 211 $red })
    Key 0x11, 0x10, 0x32; Rest 700; Shot 'pane-7-tiles'
    # As fast as somebody holds an arrow down
    foreach ($i in 1..60) { foreach ($c in 0x27, 0x25) { [U]::keybd_event($c, 0, 0, $zero); [U]::keybd_event($c, 0, 2, $zero) }; Rest 12 }; Rest 500; Check 'it follows quick steps to the end' (Until { Like 850 211 $red })
    Press 950 112; Rest 300; Check 'the button closes it' (-not (Kept)); Shot 'pane-8-closed'
    "memory: $([math]::Round((Get-Process -Id $mine[0]).PrivateMemorySize64 / 1MB, 1)) MB"
  }
  if ($Part -eq 'frame') {
    # Rows: Sub, Target, notes.txt
    function Wide { $q = New-Object U+R; [void][U]::GetWindowRect($h, [ref]$q); $q.Rt - $q.L }
    function Side($b) { $p = At 500 500; Go $p; if (Over $p) { [U]::mouse_event(0x80, 0, 0, $b, $zero); Rest 40; [U]::mouse_event(0x100, 0, 0, $b, $zero); Rest 250 } else { Check 'our window is under the pointer' $false } }
    Twice 300 (Row 0); Check 'a folder opens' (Until { (Title) -like '*\in\Sub' }); Side 1; Check 'the side button goes back' (Until { (Title) -like '*\in' }); Side 2; Check 'and the other one forward' (Until { (Title) -like '*\in\Sub' })
    Key 0xA6; Check 'the key of a keyboard goes back, too' (Until { (Title) -like '*\in' })
    Press 100 (209 + $od); Check 'a pinned folder opens' (Until { (Title) -like '*\in\Sub' }); Side 1; [void](Until { (Title) -like '*\in' })
    Press 100 (305 + $od); Check 'a pinned file is opened with its program' (Until { (Test-Path "$Work\opened.txt") -and (Get-Content "$Work\opened.txt") -eq "$Work\plan.txt" }); Shot 'frame-1'
    # Quick access, which is a list of the test here
    function Pinned($name) { [bool](@(Get-Content "$Work\pins.txt") -like "*`t1`t*\$name") }
    Check 'the menu of a folder pins it' ((Choose 300 (Row 1) 'Pin to Quick') -and (Until { Pinned 'Target' })); Rest 400; Shot 'frame-9-pinned'
    Press 100 (241 + $od); Check 'it is at the side' (Until { (Title) -like '*\Target' }); Side 1; [void](Until { (Title) -like '*\in' })
    Press 100 (241 + $od) 8 16; Rest 300; Shot 'frame-10-side-menu'; Pick 'Unpin from Quick'; Check 'the side pane unpins it' (Until { -not (Pinned 'Target') }); Check 'and only that one' ((Pinned 'Sub') -and (Pinned 'plan.txt')); Rest 400
    Check 'a pinned folder opens in a new tab from there' ((Choose 100 (209 + $od) 'Open in new tab') -and (Until { (Title) -like '*\in\Sub' })); Press 475 24; [void](Until { (Title) -like '*\in' })
    Check 'a pinned file is unpinned' ((Choose 100 (305 + $od) 'Unpin from Quick') -and (Until { -not (Pinned 'plan.txt') })); Rest 400
    Press 300 (Row 1) 0x20 0x40; Check 'the wheel opens a folder in a new tab' (Until { (Title) -like '*\Target' }); Shot 'frame-2-tabs'; Press 475 24; Check 'the cross closes it' (Until { (Title) -like '*\in' })
    # The title bar: larger, back, moved, half of the screen, small
    $was = Wide; Press 931 15; Check 'the middle button fills the screen' (Until { (Wide) -gt 1900 }); Rest 300; Shot 'frame-4-full'
    $s = [System.Windows.Forms.Screen]::PrimaryScreen.WorkingArea; $a = At 0 0; Check "nothing of it is cut off ($($a.Y))" ($a.Y -eq $s.Top); $w = $s.Width / $k
    Press ($w - 69) 15; Check 'and gives the old size back' (Until { (Wide) -eq $was }); $q = New-Object U+R; [void][U]::GetWindowRect($h, [ref]$q)
    Drag (At 600 15) (At 640 35); $r = New-Object U+R; [void][U]::GetWindowRect($h, [ref]$r); Check 'the title bar moves the window' ($r.L -gt $q.L -and $r.T -gt $q.T)
    [void][U]::SetWindowPos($h, [IntPtr](-1), 0, 0, [int]($s.Width / 2), $s.Height, 0x10); Rest 400; Check 'it takes half of the screen' ((Wide) -eq [int]($s.Width / 2)); Shot 'frame-5-half'
    Twice 300 (Row 0); Check 'where everything still works' (Until { (Title) -like '*\in\Sub' }); Side 1
    [void][U]::SetWindowPos($h, [IntPtr](-1), 0, 0, 10, 10, 0x10); Rest 400; Check "the smallest size ($(Wide))" ((Wide) -le 420 * $k); Shot 'frame-6-small'
    Key 0x11, 0x46; Check 'the search has room there, too' (Fill 'note'); Rest 200; Shot 'frame-7-small-search'; Key 0x1B; Rest 200
    [void][U]::SetWindowPos($h, [IntPtr](-1), 200, 100, [int](900 * $k), [int](500 * $k), 0x10); Rest 300; $x = Pixel 863 479; Press 863 479; Rest 300; Shot 'frame-3-icons'; Go (At 500 300); $y = Pixel 863 479; Check 'the button at the bottom shows large icons' ($x.ToArgb() -ne $y.ToArgb()); Press 836 479; Rest 200
    $c = At (900 - 15 - 23) 15; Go $c; Rest 200; Shot 'frame-8-close'; [U]::mouse_event(2, 0, 0, 0, $zero); Rest 40; [U]::mouse_event(4, 0, 0, 0, $zero)
    Check 'the cross closes the window' (Until { -not (Get-Process -Id $mine[0] -ErrorAction SilentlyContinue) }); Check "its size is kept ($(Get-Content "$Work\home\window.txt"))" ((Get-Content "$Work\home\window.txt") -like '900 500 0*')
    $h = Start-Files $in; Check 'and the next one has it' ([math]::Abs((Wide) - 900 * $k) -le 2)
  }
  if ($Part -eq 'far') {
    # Rows: Sub, Target, notes.txt, tool.exe
    $ps = "*\WindowsPowerShell\v1.0\powershell.exe`t-NoExit -Command `"Set-Location -LiteralPath '$in'`"*"
    Press 594 112; Check 'the button asks for PowerShell as administrator' ((Until { @(Asked).Count -eq 1 }) -and @(Asked)[0] -like $ps -and @(Asked)[0] -like "runas`t*")
    Check 'the menu runs a program as administrator' ((Choose 300 (Row 3) 'Run as administrator') -and (Until { @(Asked).Count -eq 2 }) -and @(Asked)[1] -eq "runas`t$in\tool.exe`t`t$in\")
    Check 'but no text' (-not (Choose 300 (Row 2) 'Run as administrator')); Check 'the menu of the folder has PowerShell too' ((Choose 500 500 'Open PowerShell as') -and (Until { @(Asked).Count -eq 3 }) -and @(Asked)[2] -like $ps)
    # With the pinned files and the drives folded in, the lines of the network are at 354 and 386
    Press 24 (273 + $od); Press 24 (322 + $od); Shot 'far-1-side'; Press 100 (354 + $od); Check 'the computers open' (Until { (Title) -like 'Network*' }); Rest 400; Shot 'far-2-computers'
    Twice 300 (Row 0); Check 'a computer opens' (Until { (Title) -eq '\\ALPHA' }); Rest 400; Shot 'far-3-shares'
    Key 0x24; Key 0x2E; Key 0x71; Rest 300; Check 'nothing gets a new name there' ([U]::FindWindowEx($h, $zero, 'Edit', $none) -eq $zero); Check 'and nothing went away' (Test-Path "$Work\empty")
    Twice 300 (Row 1); Check 'a shared folder opens' (Until { (Title) -eq '\\ALPHA\Films' }); Rest 400; Shot 'far-4-folder'; Set-Content "$Work\films\new.txt" 'n'; Rest 700; Shot 'far-4b-new'; Remove-Item "$Work\films\new.txt"; Rest 700
    Twice 300 (Row 0); Check 'and one in it' (Until { (Title) -eq '\\ALPHA\Films\old' }); Rest 300; Press 120 64; Rest 400; Press 120 64; [void](Until { (Title) -eq '\\ALPHA' }); Rest 400
    Key 0x0D; Check 'going up picks where one came from' (Until { (Title) -eq '\\ALPHA\Films' }); Rest 200
    # One that does not answer for three seconds
    $c = [Diagnostics.Stopwatch]::StartNew(); Press 735 64; Check 'a path can be typed' (Name '\\GAMMA'); Check "it does not hold up the window ($($c.ElapsedMilliseconds) ms)" ((Title) -eq '\\GAMMA' -and $c.ElapsedMilliseconds -lt 2500); Shot 'far-5-waiting'
    Key 0x08; Check 'one can go elsewhere meanwhile' ((Title) -eq '\\ALPHA\Films'); Rest 3500; Shot 'far-6-still-there'
    Press 735 64; [void](Name '\\GAMMA'); Rest 3600; Shot 'far-7-silent'; Press 735 64; [void](Name '\\BETA'); Rest 500; Shot 'far-8-refused'
    Press 735 64; Check 'the network opens by its name' ((Name 'network') -and (Title) -like 'Network*'); Rest 300; Key 0x11, 0x46; Check 'the filter works there' (Fill 'gam'); Rest 200; Shot 'far-9-filter'; Key 0x1B; Rest 200
    Press 100 (386 + $od); Check 'Windows opens its window for a new drive' (Until { (Dialog) -ne $zero } 10000); $d = Dialog; $l = Title; Rest 300; if ($d -ne $zero) { Check 'the folder window can be painted meanwhile' ($l -like 'Network*'); [void][U]::PostMessageW($d, 0x10, $zero, $zero); Check 'and it closes again' (Until { (Dialog) -eq $zero }) }
    Check 'nothing else was started' (@(Asked).Count -eq 3)
    "memory: $([math]::Round((Get-Process -Id $mine[0]).PrivateMemorySize64 / 1MB, 1)) MB"
  }
  if ($Part -eq 'look') {
    Press (242 + 132 + 66) 197; Key 0x20; Check 'the space bar shows the picture' (Until { Like 500 330 $red }); Shot 'look-picture'
    Key 0x27; Check 'an arrow goes to the next one' (Until { Like 500 330 $blue }); Key 0x1B; Rest 200; Check 'Escape closes it' (-not (Like 500 330 $blue))
    # From here on: q1, r1, r2, s1, t1, u1, v1 after six pictures
    Key 0x24; foreach ($i in 1..7) { Key 0x27 }; Key 0x20
    Check 'a picture stands the way the camera was held' ((Until { Like 560 330 $red }) -and (Like 440 330 $blue)); Shot 'look-turned'
    Key 0x27; Check 'a Photoshop file' (Until { Like 500 330 $gold }); Key 0x27; Check 'and one that is not packed' (Until { Like 500 330 $green })
    Key 0x27; Rest 1800; Shot 'look-sound'; $bar = [System.Drawing.Color]::FromArgb(208, 208, 212); Check 'music plays' (Until { Like 96 613 $bar })
    Key 0x27; Check 'a film plays' (Until { Like 500 330 $blue }); Shot 'look-film'; Press 500 330; Rest 300; Shot 'look-paused'; Press 700 613; Rest 500; Check 'a click on the line goes there' (Like 600 613 $bar)
    Key 0x27; Rest 300; Shot 'look-text'; Key 0x22; Shot 'look-text-down'; Key 0x27; Rest 700; Shot 'look-other'
    Key 0x24; Rest 300; Shot 'look-folder'; Press 20 300; Check 'a click beside it closes it' (Until { Like (242 + 132 + 66) 197 $red })
    "memory: $([math]::Round((Get-Process -Id $mine[0]).PrivateMemorySize64 / 1MB, 1)) MB"
  }
} catch { Check "the test ran to its end: $_ ($($_.InvocationInfo.ScriptLineNumber))" $false } finally {
  foreach ($c in 0x10, 0x11) { [U]::keybd_event($c, 0, 2, $zero) }
  [void][U]::SetCursorPos($old.X, $old.Y)
  foreach ($i in $mine) { $w = Window $i; if ($w -ne $zero) { [void][U]::PostMessageW($w, 0x10, $zero, $zero) } }; Rest 900
  # After an entry of Windows' menu the program stays for up to ten seconds, for what that began.
  if ($Part -eq 'wipe') { $c = [Diagnostics.Stopwatch]::StartNew(); [void](Until { -not (Get-Process -Id $mine -ErrorAction SilentlyContinue) } 12000); "gone after $($c.ElapsedMilliseconds) ms" }
  foreach ($i in $mine) { if (Get-Process -Id $i -ErrorAction SilentlyContinue) { Check "window $i closes itself" $false; Stop-Process -Id $i -Force } }
  # Only what this test deleted leaves the bin again: the files and the notes Windows keeps beside them.
  foreach ($i in InBin) { $p = $i.Path; Remove-Item -LiteralPath $p, (Join-Path (Split-Path $p) ('$I' + (Split-Path $p -Leaf).Substring(2))) -Recurse -Force }
  Remove-Item $Work -Recurse -Force
  if ($Part -eq 'undo') { if ($text) { [Windows.Forms.Clipboard]::SetText($text) } else { [Windows.Forms.Clipboard]::Clear() } }
}
"$script:bad failed"

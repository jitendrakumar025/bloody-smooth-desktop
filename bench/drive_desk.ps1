# Drives the menu of the desktop with the real mouse and keys. -Part window: a folder window of Explorer on throwaway files stands for the desktop,
# so nothing on the real one is touched. -Part real: the real desktop, with one file of this test that is taken away again; what is seen there is not kept.
# Nothing is started as administrator, it is only written down. The clipboard gets its text back; the test does not start when it holds anything else.
param([string]$Exe, [string]$Dir, [ValidateSet('window', 'real')][string]$Part = 'window', [switch]$Light)
Add-Type -AssemblyName System.Windows.Forms, System.Drawing, UIAutomationClient, UIAutomationTypes
$source = [IO.File]::ReadAllText("$PSScriptRoot\drive_files.ps1"); $from = $source.IndexOf("Add-Type @'") + 11
Add-Type $source.Substring($from, $source.IndexOf("`n'@", $from) - $from) -ReferencedAssemblies System.Drawing
Add-Type 'using System; using System.Runtime.InteropServices; public class V { [DllImport("user32")] public static extern IntPtr GetAncestor(IntPtr h, uint f); [DllImport("user32")] public static extern bool SetForegroundWindow(IntPtr h); }'
[void][U]::SetProcessDpiAwarenessContext([IntPtr](-4))
$zero = [IntPtr]::Zero; $none = [NullString]::Value; $script:bad = 0
if ([U]::Idle() -lt 8000) { 'somebody is using the computer, try later'; return }
function Rest($ms) { $e = (Get-Date).AddMilliseconds($ms); while ((Get-Date) -lt $e) { [System.Windows.Forms.Application]::DoEvents(); Start-Sleep -Milliseconds 10 } }
function Check($what, $ok) { if ($ok) { "ok    $what" } else { "FAIL  $what"; $script:bad++ } }
function Until($test, $ms = 4000) { $e = (Get-Date).AddMilliseconds($ms); while ((Get-Date) -lt $e) { if (& $test) { return $true }; Rest 40 }; $false }
$Work = "$env:TEMP\bloody-smooth-desk"; $in = "$Work\files"
if (Test-Path $Work) { "$Work exists already; not started"; exit 1 }
if (-not (Test-Path $Exe)) { "FAIL  $Exe is not there"; exit 1 }
$formats = @([Windows.Forms.Clipboard]::GetDataObject().GetFormats()); $text = [Windows.Forms.Clipboard]::GetText()
if ($formats -and -not $text) { 'the clipboard holds something other than text; not started'; exit 1 }
[void](New-Item -ItemType Directory "$Work\home", "$in\Old things", "$Work\else"); "name=Ada`ntheme=$([int][bool]$Light)`ndesktop_menu=1" | Set-Content "$Work\home\settings.txt" -Encoding ASCII
Set-Content "$in\alpha.txt" 'alpha text'; Set-Content "$in\beta.txt" ('b' * 5000); Set-Content "$in\gamma.exe" 'not a program'; Set-Content "$Work\else\guest.txt" 'guest'; Set-Content "$Work\else\alpha.txt" 'another alpha'
$env:BLOODY_SMOOTH_HOME = "$Work\home"; $env:BLOODY_SMOOTH_SILENT = '1'; $env:BLOODY_SMOOTH_TEST_ADMIN = "$Work\admin.txt"
$k = [System.Drawing.Graphics]::FromHwnd($zero).DpiX / 96; $old = [System.Windows.Forms.Cursor]::Position; $shell = New-Object -ComObject Shell.Application; $h = $zero; $p = $null; $had = @(Get-Process -Name ([IO.Path]::GetFileNameWithoutExtension($Exe)) -ErrorAction SilentlyContinue | ForEach-Object Id)
function Is($path) { Test-Path -LiteralPath "$in\$path" }
function InBin { @($shell.NameSpace(10).Items() | Where-Object { $_.ExtendedProperty('System.Recycle.DeletedFrom') -like "$Work\*" }) }
function Go($q) { [void][U]::SetCursorPos($q.X, $q.Y); [U]::mouse_event(1, 1, 0, 0, $zero); Rest 60 }
function Under($q) { [V]::GetAncestor([U]::WindowFromPoint($q), 2) }
function Right($q) { if ($null -eq $q) { Check 'the icon to click is there' $false; return }; Go $q; if ((Under $q) -ne $h) { Check "the window of the test is at $($q.X), $($q.Y)" $false; return }; [U]::mouse_event(8, 0, 0, 0, $zero); Rest 40; [U]::mouse_event(16, 0, 0, 0, $zero); Rest 100 }
function Line-At($line) { $q = New-Object System.Drawing.Point; if ([U]::Line([uint32]$p.Id, $line, [ref]$q)) { $q } }
function Press-Line($line) { $q = $null; if (-not (Until { $script:spot = Line-At $line; $null -ne $script:spot } 2500)) { [U]::keybd_event(0x1B, 0, 0, $zero); [U]::keybd_event(0x1B, 0, 2, $zero); Rest 200; return $false }; Go $script:spot; [U]::mouse_event(2, 0, 0, 0, $zero); Rest 40; [U]::mouse_event(4, 0, 0, 0, $zero); Rest 250; $true }
# Chooses a line of the menu that a right click at a place opens, going through a menu in it when there are two.
function Choose($q, $line, $then) { Right $q; if (-not (Press-Line $line)) { return $false }; if ($then) { return (Press-Line $then) }; $true }
function Key([int[]]$all) {
  if ([U]::GetForegroundWindow() -ne $h) { $c = New-Object Text.StringBuilder 80; [void][U]::GetClassName([U]::GetForegroundWindow(), $c, 80); Check "the desktop has the keyboard before key $all, not a $c" $false; return }
  foreach ($c in $all) { [U]::keybd_event($c, 0, 0, $zero); Rest 15 }; for ($i = $all.Count - 1; $i -ge 0; $i--) { [U]::keybd_event($all[$i], 0, 2, $zero); Rest 15 }; Rest 200
}
function Type-In($s) { if ([U]::GetForegroundWindow() -ne $h) { Check "the desktop has the keyboard before '$s'" $false; return }; [System.Windows.Forms.SendKeys]::SendWait($s); Rest 300 }
# The middle of the icon with a name, from the names that Windows tells to screen readers.
function Icon($name) {
  $root = [Windows.Automation.AutomationElement]::FromHandle($h); $a = New-Object Windows.Automation.PropertyCondition ([Windows.Automation.AutomationElement]::ControlTypeProperty), ([Windows.Automation.ControlType]::ListItem)
  foreach ($e in $root.FindAll('Descendants', $a)) { if ($e.Current.Name -eq $name -or $e.Current.Name -eq [IO.Path]::GetFileNameWithoutExtension($name)) { $r = $e.Current.BoundingRectangle; if ($r.Width -gt 0) { return (New-Object System.Drawing.Point ([int]($r.X + $r.Width / 2)), ([int]($r.Y + $r.Height * 0.4))) } } }
}
function Shot($name) { Rest 150; $q = New-Object U+R; [void][U]::GetWindowRect($h, [ref]$q); $b = New-Object System.Drawing.Bitmap ($q.Rt - $q.L), ($q.B - $q.T); [System.Drawing.Graphics]::FromImage($b).CopyFromScreen($q.L, $q.T, 0, 0, $b.Size); $b.Save("$Dir\$name.png") }
function Asked { if (Test-Path "$Work\admin.txt") { @(Get-Content "$Work\admin.txt" -Encoding UTF8) } else { @() } }
# Up to 0.33.0 a running bar asks for what is copied while the clipboard is still being filled, so this answers between the tries.
function Put-Data($d) { for ($i = 0; ; $i++) { try { [Windows.Forms.Clipboard]::SetDataObject($d, $true, 0, 0); return } catch { if ($i -eq 30) { throw }; [Windows.Forms.Application]::DoEvents(); Start-Sleep -Milliseconds 50 } } }
function Put-Files($all, $cut) { $l = New-Object System.Collections.Specialized.StringCollection; foreach ($f in $all) { [void]$l.Add($f) }; $d = New-Object System.Windows.Forms.DataObject; $d.SetFileDropList($l); if ($cut) { $d.SetData('Preferred DropEffect', (New-Object IO.MemoryStream (, [byte[]](2, 0, 0, 0)))) }; Put-Data $d; Rest 200 }
# The visible windows of a program, with their place, for finding out what went wrong.
function Windows-Of($id) { $w = $zero; while (($w = [U]::FindWindowEx($zero, $w, $none, $none)) -ne $zero) { $o = 0; [void][U]::GetWindowThreadProcessId($w, [ref]$o); if ($o -eq $id -and [U]::IsWindowVisible($w)) { $c = New-Object Text.StringBuilder 80; [void][U]::GetClassName($w, $c, 80); $s = New-Object Text.StringBuilder 100; [void][U]::GetWindowText($w, $s, 100); $q = New-Object U+R; [void][U]::GetWindowRect($w, [ref]$q); "window $c '$s' $($q.L),$($q.T) to $($q.Rt),$($q.B)" } } }
# Windows of ours that this test opened, folder windows for example.
function Mine-Open { @(Get-Process -Name ([IO.Path]::GetFileNameWithoutExtension($Exe)) -ErrorAction SilentlyContinue | Where-Object { $_.Id -ne $p.Id -and $had -notcontains $_.Id }) }
try {
  if ($Part -eq 'window') {
    $before = @($shell.Windows() | ForEach-Object { $_.HWND }); Start-Process explorer.exe "`"$in`""
    [void](Until { $script:win = @($shell.Windows() | Where-Object { $_.LocationURL -like '*bloody-smooth-desk/files' })[0]; $null -ne $script:win } 10000)
    if (-not $win -or $before -contains $win.HWND) { 'Explorer did not open a window of its own; not started'; return }
    $h = [IntPtr]$win.HWND; [void][U]::SetWindowPos($h, [IntPtr](-1), 200, 60, [int](1000 * $k), [int](600 * $k), 0); Rest 1200
    $view = $win.Document; $s = New-Object Text.StringBuilder 300; [void][U]::GetWindowText($h, $s, 300); $env:BLOODY_SMOOTH_TEST_DESK = "$s"; $env:BLOODY_SMOOTH_TEST_DESK_DIR = $in
    $view.CurrentViewMode = 1; $view.IconSize = 48; Rest 500
    $p = Start-Process $Exe -PassThru; Rest 2500
    $q = New-Object U+R; [void][U]::GetWindowRect($h, [ref]$q); $empty = New-Object System.Drawing.Point ([int]($q.Rt - 120 * $k)), ([int]($q.B - 120 * $k))
    Right $empty; Check 'a right click on an empty place opens our menu' (Until { $null -ne (Line-At 'Bloody Smooth settings') } 2500); Go (Line-At 'View'); Check 'its first line opens a menu of its own' (Until { $null -ne (Line-At 'Large icons') } 2500); Shot 'desk-1-view'; Check 'and large icons come' ((Press-Line 'Large icons') -and (Until { $view.IconSize -eq 96 }))
    Check 'the desktop has the keyboard afterwards' ([U]::GetForegroundWindow() -eq $h)
    Check 'small icons' ((Choose $empty 'View' 'Small icons') -and (Until { $view.IconSize -eq 32 })); Check 'medium icons' ((Choose $empty 'View' 'Medium icons') -and (Until { $view.IconSize -eq 48 }))
    Check 'sorting by size, large ones first' ((Choose $empty 'Sort by' 'Size') -and (Until { $view.SortColumns -like '*System.Size*' })); $a = $view.SortColumns
    Check 'again turns it around' ((Choose $empty 'Sort by' 'Size') -and (Until { $view.SortColumns -ne $a })); "$a then $($view.SortColumns)"; Check 'and by name' ((Choose $empty 'Sort by' 'Name') -and (Until { $view.SortColumns -like '*ItemNameDisplay*' }))
    $a = $view.FolderFlags; [void](Choose $empty 'View' 'Align icons'); Rest 400; "flags $a then $($view.FolderFlags)"; [void](Choose $empty 'View' 'Show desktop icons'); Check 'the icons can be hidden' (Until { $view.FolderFlags -band 0x1000 }); Shot 'desk-2-hidden'
    [void](Choose $empty 'New folder'); Rest 1200; $e = [Windows.Automation.AutomationElement]::FocusedElement.Current.ClassName; Check "without icons no field for a name opens ($e)" ($e -ne 'UIRenameTextElement' -and (Is 'New folder')); if (Is 'New folder') { [IO.Directory]::Delete("$in\New folder") }; Rest 500; Check 'and shown again' ((Choose $empty 'View' 'Show desktop icons') -and (Until { -not ($view.FolderFlags -band 0x1000) })); Check 'reading it again' (Choose $empty 'Refresh'); Rest 600
    # New ones, with their names typed where they are
    Check 'a new folder' ((Choose $empty 'New folder') -and (Until { Is 'New folder' })); Rest 1500; Shot 'desk-3-new'; Type-In 'Made here{ENTER}'; Check 'gets the name that is typed' (Until { Is 'Made here' })
    Check 'a new text document' ((Choose $empty 'New text document') -and (Until { Is 'New text document.txt' })); Rest 1500; Shot 'desk-3-text'; Type-In 'Notes{ENTER}'; Rest 500; "files: $((Get-ChildItem $in | ForEach-Object Name) -join ', ')"; Check 'gets one too' (Until { @(Get-ChildItem $in -Filter 'Notes*').Count -eq 1 })
    # Pasting
    Put-Files @("$Work\else\guest.txt") $false; Go $empty; [U]::mouse_event(2, 0, 0, 0, $zero); [U]::mouse_event(4, 0, 0, 0, $zero); Rest 200; Key 0x11, 0x56; Check 'Ctrl+V pastes' (Until { Is 'guest.txt' }); Rest 900
    Right $empty; Check 'and the menu undoes it, so it was ours' ((Press-Line 'Undo copying') -and (Until { -not (Is 'guest.txt') })); Rest 700
    Check 'Paste in the menu' ((Choose $empty 'Paste') -and (Until { Is 'guest.txt' })); Rest 700; Check 'Paste shortcut' ((Choose $empty 'Paste shortcut') -and (Until { Is 'guest.txt - Shortcut.lnk' }))
    $l = (New-Object -ComObject WScript.Shell).CreateShortcut("$in\guest.txt - Shortcut.lnk"); Check 'it leads to the file' ($l.TargetPath -eq "$Work\else\guest.txt"); Rest 600
    Put-Files @("$in\beta.txt") $false; Key 0x11, 0x56; Check 'a copy in the same place gets a name of its own' (Until { @(Get-ChildItem $in -Filter 'beta*').Count -eq 2 }); Rest 600
    Put-Files @("$Work\else\guest.txt") $true; Remove-Item "$in\guest.txt"; Rest 500; Key 0x11, 0x56; Check 'what was cut moves' (Until { (Is 'guest.txt') -and -not (Test-Path "$Work\else\guest.txt") }); Rest 600
    Set-Clipboard 'only text'; Key 0x11, 0x56; Rest 400; Right $empty; Check 'text is nothing to paste here' ($null -ne (Until { $null -ne (Line-At 'Paste') } 1500)); [void](Press-Line 'Refresh'); Rest 300
    # A name that is there already: Windows asks, and the question must be seen
    foreach ($round in 1..5) {
      Put-Files @("$Work\else\alpha.txt") $false; Key 0x11, 0x56; $ask = Until { [U]::GetForegroundWindow() -ne $h } 6000; $w = [U]::GetForegroundWindow(); $o = 0; [void][U]::GetWindowThreadProcessId($w, [ref]$o); $s = New-Object Text.StringBuilder 200; [void][U]::GetWindowText($w, $s, 200)
      if ($o -ne $p.Id) { Rest 2500; Windows-Of $p.Id }; Check "for a name that is there already Windows asks, in front ($s)" ($ask -and $o -eq $p.Id); if ($o -eq $p.Id) { [void][U]::PostMessageW($w, 0x10, $zero, $zero) }; Rest 800; Check 'and closing the question changes nothing' ((Get-Content "$in\alpha.txt") -eq 'alpha text')
    }
    # Files
    $a = Icon 'alpha.txt'; Right $a; Check 'a file has its own menu' (Until { $null -ne (Line-At 'Create shortcut') } 2500); Shot 'desk-4-file'; Check 'Create shortcut' ((Press-Line 'Create shortcut') -and (Until { Is 'alpha.txt - Shortcut.lnk' })); Rest 700
    Check 'the click picked it' (@($view.SelectedItems()).Count -eq 1)
    Check 'Copy as path' (Choose (Icon 'alpha.txt') 'Copy as path'); Check 'gives the path' ([Windows.Forms.Clipboard]::GetText() -eq "$in\alpha.txt")
    Check 'Rename' (Choose (Icon 'alpha.txt') 'Rename'); Rest 600; Shot 'desk-5-rename'; Type-In 'omega{ENTER}'; Check 'and its new name' (Until { (Is 'omega.txt') -or (Is 'omega') }); Get-ChildItem $in -Filter 'omega*' | ForEach-Object Name; Rest 500
    Check 'a program can be run as administrator' ((Choose (Icon 'gamma.exe') 'Run as administrator') -and (Until { @(Asked).Count -eq 1 }) -and @(Asked)[0] -like "runas`t$in\gamma.exe*"); Check 'and PowerShell' ((Choose $empty 'Open PowerShell') -and (Until { @(Asked).Count -eq 2 }) -and @(Asked)[1] -like "*Set-Location -LiteralPath '$in'*")
    # Two at once: a click with Ctrl, then the menu on one of them
    $a = Icon 'gamma.exe'; $b = Icon 'beta.txt'; Go $a; [U]::mouse_event(2, 0, 0, 0, $zero); [U]::mouse_event(4, 0, 0, 0, $zero); Rest 200; [U]::keybd_event(0x11, 0, 0, $zero); Go $b; [U]::mouse_event(2, 0, 0, 0, $zero); [U]::mouse_event(4, 0, 0, 0, $zero); Rest 100; [U]::keybd_event(0x11, 0, 2, $zero); Rest 300; "picked: $(@($view.SelectedItems() | ForEach-Object Name) -join ', ')"; Right $b; Shot 'desk-6-two'; [U]::keybd_event(0x1B, 0, 0, $zero); [U]::keybd_event(0x1B, 0, 2, $zero); Rest 300
    Check 'two files are packed together' ((Choose $b 'Pack into') -and (Until { @(Get-ChildItem $in -Filter '*.zip').Count -eq 1 } 6000)); Rest 1200; $z = @(Get-ChildItem $in -Filter '*.zip')[0].Name; Add-Type -AssemblyName System.IO.Compression.FileSystem; if (-not $z) { throw 'no archive' }; $y = [IO.Compression.ZipFile]::OpenRead("$in\$z"); Check 'both are in it' ($y.Entries.Count -eq 2); $y.Dispose()
    $n = @(Get-ChildItem $in -Directory).Count; Check 'and unpacked' ((Choose (Icon $z) 'Unpack') -and (Until { @(Get-ChildItem $in -Directory).Count -eq $n + 1 } 6000)); Rest 900
    Check 'a folder opens in our window' ((Choose (Icon 'Old things') 'Open') -and (Until { @(Mine-Open).Count -eq 1 } 5000)); Rest 1200; foreach ($g in Mine-Open) { "its title: $($g.MainWindowTitle)"; Stop-Process -Id $g.Id }; [void][V]::SetForegroundWindow($h); Rest 400
    Check 'Delete' ((Choose (Icon 'gamma.exe') 'Delete') -and (Until { -not (Is 'gamma.exe') } 15000)); Rest 900; Check 'it is in the Recycle Bin' (@(InBin).Count -ge 1); Check 'and Undo brings it back' ((Choose $empty 'Undo deleting') -and (Until { Is 'gamma.exe' })); Rest 700
    Right $empty; Check 'Escape closes the menu' (Until { $null -ne (Line-At 'Refresh') } 2500); [U]::keybd_event(0x1B, 0, 0, $zero); [U]::keybd_event(0x1B, 0, 2, $zero); Rest 300; Check 'really' ($null -eq (Line-At 'Refresh'))
    "memory: $([math]::Round((Get-Process -Id $p.Id).PrivateMemorySize64 / 1MB, 1)) MB"
  } else {
    $name = 'bloody smooth sample 7341.txt'; $mine = Join-Path ([Environment]::GetFolderPath('Desktop')) $name; if (Test-Path -LiteralPath $mine) { 'the sample file is there already; not started'; return }
    Set-Content "$Work\else\$name" 'sample'; $p = Start-Process $Exe -PassThru; Rest 2500
    [U]::keybd_event(0x5B, 0, 0, $zero); [U]::keybd_event(0x44, 0, 0, $zero); Rest 40; [U]::keybd_event(0x44, 0, 2, $zero); [U]::keybd_event(0x5B, 0, 2, $zero); $shown = $true; Rest 1200
    $wa = [Windows.Forms.Screen]::PrimaryScreen.WorkingArea; $empty = New-Object System.Drawing.Point ($wa.Left + [int]($wa.Width / 2)), ($wa.Top + [int]($wa.Height * 0.4)); $h = Under $empty
    $c = New-Object Text.StringBuilder 80; [void][U]::GetClassName($h, $c, 80); if ("$c" -notin 'WorkerW', 'Progman') { Check "the desktop is there, not a $c" $false; return }
    Right $empty; Check 'our menu opens on the real desktop' (Until { $null -ne (Line-At 'Refresh') } 2500); [U]::keybd_event(0x1B, 0, 0, $zero); [U]::keybd_event(0x1B, 0, 2, $zero); Rest 400
    Put-Files @("$Work\else\$name") $false; Check 'the desktop has the keyboard' ([U]::GetForegroundWindow() -eq $h); Key 0x11, 0x56; Check 'Ctrl+V puts the sample file there' (Until { Test-Path -LiteralPath $mine }); $put = $true; Rest 1500
    # Icons that are switched off stay off: this test changes nothing about the view.
    if ((Get-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\Advanced').HideIcons -eq 1) { 'the icons of the desktop are switched off, so the menu of files is not tried here'; return }
    $a = Icon $name; if (-not $a) { $all = [Windows.Automation.AutomationElement]::FromHandle([U]::WindowFromPoint($empty)); "at the pointer: $($all.Current.ClassName), items: $($all.FindAll('Descendants', (New-Object Windows.Automation.PropertyCondition ([Windows.Automation.AutomationElement]::ControlTypeProperty), ([Windows.Automation.ControlType]::ListItem))).Count), root: $c"; Rest 2500; $a = Icon $name }; Check 'its icon is there' ($null -ne $a)
    if ($a) { Set-Clipboard 'nothing yet'; Check 'it has the menu of files' (Choose $a 'Copy as path'); Check 'and it is exactly this file' ([Windows.Forms.Clipboard]::GetText() -eq $mine) }
  }
} catch { Check "the test ran to its end: $_ ($($_.InvocationInfo.ScriptLineNumber))" $false } finally {
  foreach ($c in 0x10, 0x11) { [U]::keybd_event($c, 0, 2, $zero) }
  [void][U]::SetCursorPos($old.X, $old.Y)
  if ($p) { foreach ($g in Mine-Open) { Stop-Process -Id $g.Id }; if (-not $p.HasExited) { Stop-Process -Id $p.Id } }
  if ($put -and (Test-Path -LiteralPath $mine)) { Remove-Item -LiteralPath $mine }
  if ($shown) { [U]::keybd_event(0x5B, 0, 0, $zero); [U]::keybd_event(0x44, 0, 0, $zero); Rest 40; [U]::keybd_event(0x44, 0, 2, $zero); [U]::keybd_event(0x5B, 0, 2, $zero); Rest 600 }
  if ($Part -eq 'window' -and $win -and $h -ne $zero) { $win.Quit(); Rest 700 }
  foreach ($i in InBin) { $r = $i.Path; Remove-Item -LiteralPath $r, (Join-Path (Split-Path $r) ('$I' + (Split-Path $r -Leaf).Substring(2))) -Recurse -Force }
  Remove-Item $Work -Recurse -Force
  if ($text) { Put-Data $text } else { [Windows.Forms.Clipboard]::Clear() }
}
"$script:bad failed"

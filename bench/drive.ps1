# Drives the folder window with posted messages on a folder of throwaway files, checks the disk after each step, and
# saves pictures. The clipboard gets its text back at the end; the test does not start when it holds anything else.
param([string]$Exe = "bloody-smooth.exe", [string]$Work = "$env:TEMP\bloody-smooth-test", [string]$Pictures = "$(Split-Path $PSScriptRoot)\out")
$r = Split-Path $PSScriptRoot
# Nobody's own pinned folders in the pictures.
$env:BLOODY_SMOOTH_TEST_PINS = "$PSScriptRoot\pins.txt"
Add-Type -AssemblyName System.Windows.Forms
Add-Type -Path (Join-Path $PSScriptRoot 'Probe.cs') -ReferencedAssemblies System.Drawing
[Probe]::Init()
Add-Type -Namespace W -Name U -MemberDefinition @'
[DllImport("user32")] public static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
[DllImport("user32", CharSet = CharSet.Unicode)] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, string l);
[DllImport("user32", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindowExW(IntPtr p, IntPtr a, string c, string t);
[DllImport("user32")] public static extern bool IsHungAppWindow(IntPtr h);
[DllImport("user32")] public static extern uint GetDpiForWindow(IntPtr h);
[DllImport("user32", CharSet = CharSet.Unicode)] public static extern int GetWindowTextW(IntPtr h, System.Text.StringBuilder s, int n);
'@
$formats = @([Windows.Forms.Clipboard]::GetDataObject().GetFormats())
$text = [Windows.Forms.Clipboard]::GetText()
if ($formats -and -not $text) { "clipboard holds something other than text ($($formats -join ', ')); not started"; exit 1 }
if (Test-Path $Work) { "$Work exists already; not started"; exit 1 }
New-Item -ItemType Directory "$Work\in", "$Work\in\Sub", "$Work\in\Target" | Out-Null
foreach ($n in 'a1.txt', 'a2.txt', 'a10.txt', 'keep.txt') { Set-Content "$Work\in\$n" $n }

$t = [Probe]::Open("$r\out\$Exe", "--files $Work\in", "$r\out", 300, 400, '')
$h = [IntPtr]$t.Hwnd; $k = [W.U]::GetDpiForWindow($h) / 96
$script:bad = 0
function At($x, $y) { [IntPtr]([int]($y * $k) * 65536 + [int]($x * $k)) }
function Click($x, $y) { [void][W.U]::PostMessageW($h, 0x201, [IntPtr]1, (At $x $y)); [void][W.U]::PostMessageW($h, 0x202, [IntPtr]0, (At $x $y)); Start-Sleep -Milliseconds 80 }
function Double($x, $y) { Click $x $y; [void][W.U]::PostMessageW($h, 0x203, [IntPtr]1, (At $x $y)); [void][W.U]::PostMessageW($h, 0x202, [IntPtr]0, (At $x $y)); Start-Sleep -Milliseconds 250 }
function Key($c) { [void][W.U]::PostMessageW($h, 0x100, [IntPtr]$c, [IntPtr]0); Start-Sleep -Milliseconds 120 }
function Row($i) { Click 300 (168 + 32 * $i + 16) }
function Enter-Text($s, $end) { $e = [W.U]::FindWindowExW($h, [IntPtr]0, 'Edit', [NullString]::Value); if ($e -eq 0) { return $false }; [void][W.U]::SendMessageW($e, 0xC, [IntPtr]0, $s); Start-Sleep -Milliseconds 150; if ($end) { [void][W.U]::PostMessageW($e, 0x100, [IntPtr]$end, [IntPtr]0) }; $true }
function InBin { , @((New-Object -ComObject Shell.Application).NameSpace(10).Items() | Where-Object { $_.ExtendedProperty('System.Recycle.DeletedFrom') -eq "$Work\in" }) }
$before = (InBin).Count
function Title { $s = New-Object Text.StringBuilder 600; [void][W.U]::GetWindowTextW($h, $s, 600); "$s" }
function Check($what, [scriptblock]$is) {
    $w = [Diagnostics.Stopwatch]::StartNew(); $ok = $false
    while (-not ($ok = & $is) -and $w.ElapsedMilliseconds -lt 4000) { Start-Sleep -Milliseconds 100 }
    if (-not $ok) { $script:bad++ }
    "{0}  {1} ({2} ms){3}" -f $(if ($ok) { 'ok ' } else { 'BAD' }), $what, $w.ElapsedMilliseconds, $(if ([W.U]::IsHungAppWindow($h)) { ' HUNG' })
}
function Shot($n) { Start-Sleep -Milliseconds 350; [Probe]::Shot($t.Hwnd, "$Pictures\step-$n.png") }
$cut, $copy, $paste, $trash, $back, $up = 280, 320, 360, 440, 30, 110

try {
    Shot 'start'
    # Rows: Sub, Target, a1, a2, a10, keep
    Row 2; Click $copy 65
    Check 'copy puts one file on the clipboard' { [Windows.Forms.Clipboard]::ContainsFileDropList() }
    Double 300 (168 + 16); Check 'a double click opens a folder' { (Title) -like '*\in\Sub' }
    Click $paste 65; Check 'paste copies' { (Test-Path "$Work\in\Sub\a1.txt") -and (Test-Path "$Work\in\a1.txt") }
    # Rows here: a1
    Start-Sleep -Milliseconds 500; Row 0; Click $copy 65; Click $paste 65; Check 'pasting where the file is makes a second copy' { @(Get-ChildItem "$Work\in\Sub").Count -eq 2 }
    Click $back 65; Check 'back' { (Title) -like '*\in' }
    Row 3; Click $cut 65; Shot 'cut'
    Double 300 (168 + 32 + 16); Click $paste 65; Check 'cut and paste moves' { (Test-Path "$Work\in\Target\a2.txt") -and -not (Test-Path "$Work\in\a2.txt") }
    Click $up 65; Check 'up' { (Title) -like '*\in' }
    # Rows: Sub, Target, a1, a10, keep
    Start-Sleep -Milliseconds 400; Row 2; Key 113; Shot 'rename'
    $null = Enter-Text 'new name.txt' 13; Check 'rename' { (Test-Path "$Work\in\new name.txt") -and -not (Test-Path "$Work\in\a1.txt") }
    Start-Sleep -Milliseconds 500; Key 113; $null = Enter-Text 'bad:name.txt' 13; Check 'a name Windows refuses changes nothing' { Test-Path "$Work\in\new name.txt" }
    Shot 'refused'
    Key 113; $null = Enter-Text 'other.txt' 27; Start-Sleep -Milliseconds 300; Check 'Escape gives a new name up' { (Test-Path "$Work\in\new name.txt") -and -not (Test-Path "$Work\in\other.txt") }
    # Rows: Sub, Target, a10, keep, new name
    Row 2; Click $trash 65; Check 'delete' { -not (Test-Path "$Work\in\a10.txt") }
    Check 'the deleted file is in the Recycle Bin' { (InBin).Count -eq $before + 1 }
    Check 'all other files are still there' { (Test-Path "$Work\in\keep.txt") -and (Test-Path "$Work\in\new name.txt") -and @(Get-ChildItem "$Work\in").Count -eq 4 }
    Click 216 65; Key 40; Key 13; Check 'New makes a folder' { Test-Path "$Work\in\New folder" }
    Start-Sleep -Milliseconds 200; Shot 'new'; $null = Enter-Text 'Made here' 13; Check 'and lets it be named at once' { (Test-Path "$Work\in\Made here") -and -not (Test-Path "$Work\in\New folder") }
    Set-Content "$Work\in\from outside.txt" x; Shot 'outside'
    Click 890 65; $null = Enter-Text 'KEEP' 0; Shot 'filter'
    Key 27
    Click 700 109; $null = Enter-Text "$Work\in\Target" 13; Check 'a typed path opens' { (Title) -like '*\in\Target' }
    Click 246 25; Check 'a new tab opens the home folder' { (Title) -eq $env:USERPROFILE }
    Click 12 25; Click 100 25; Check 'the first tab is still where it was' { (Title) -like '*\in\Target' }
    Click 80 400; Start-Sleep -Milliseconds 300; "side pane went to: $(Title)"
    Key 116; Shot 'pc'
    "memory: $([math]::Round((Get-Process -Id $t.Pid).PrivateMemorySize64 / 1MB, 1)) MB"
} finally {
    $closed = [Probe]::Close($t); "closed itself: $closed"
    if (-not $closed) { Stop-Process -Id $t.Pid -Force }
    # Only what this test deleted leaves the bin again: the file and the note Windows keeps beside it.
    $mine = InBin
    foreach ($i in $mine) { $p = $i.Path; Remove-Item -LiteralPath $p, (Join-Path (Split-Path $p) ('$I' + (Split-Path $p -Leaf).Substring(2))) -Recurse -Force }
    Remove-Item $Work -Recurse -Force
    if ($text) { [Windows.Forms.Clipboard]::SetText($text) } else { [Windows.Forms.Clipboard]::Clear() }
}
"failed checks: $script:bad"

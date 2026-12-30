# Switches "Replace File Explorer" on for real, for some seconds, and back. What Windows has now is saved first and compared at the end.
# It has to run outside of any packaged app, because Windows gives those a private copy of the registry. Only sample folders are opened.
param([string]$Exe, [string]$Keep)
Add-Type -AssemblyName System.Windows.Forms, UIAutomationClient, UIAutomationTypes
Add-Type 'using System; using System.Text; using System.Runtime.InteropServices; public class W { [DllImport("user32", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindowW(string c, string t); [DllImport("user32")] public static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l); [DllImport("user32")] public static extern IntPtr GetForegroundWindow(); [DllImport("user32")] public static extern bool SetForegroundWindow(IntPtr h); [DllImport("kernel32", CharSet = CharSet.Unicode)] public static extern int GetCurrentPackageFullName(ref int n, StringBuilder s); }'
$zero = [IntPtr]::Zero; $bad = 0; $n = 0; $name = [IO.Path]::GetFileNameWithoutExtension($Exe); $out = "$Keep\real.txt"; Set-Content $out "started $(Get-Date -Format HH:mm:ss)"
function Say($s) { $s; Add-Content $out $s }
function Check($what, $ok) { if ($ok) { Say "ok    $what" } else { Say "FAIL  $what"; $script:bad++ } }
function Until($test, $ms = 6000) { $e = (Get-Date).AddMilliseconds($ms); while ((Get-Date) -lt $e) { if (& $test) { return $true }; [Windows.Forms.Application]::DoEvents(); Start-Sleep -Milliseconds 60 }; $false }
if ([W]::GetCurrentPackageFullName([ref]$n, $null) -ne 15700) { Say 'this runs inside a packaged app; not started'; return }
if (Get-Process $name -ErrorAction SilentlyContinue) { Say 'the program for the test is running already; not started'; return }
$work = "$env:TEMP\bloody-smooth-real"; if (Test-Path $work) { Say "$work exists already; not started"; return }
[void](New-Item -ItemType Directory "$work\home", "$work\sample one\sample two"); Set-Content "$work\sample one\sample two\deep.txt" 'deep'
Set-Content "$work\home\settings.txt" "name=Ada`nfolders=1" -Encoding ASCII
function Entries { $all = ''; foreach ($k in 'Directory', 'Drive', 'Folder') { $t = "$work\e.reg"; Remove-Item $t -ErrorAction SilentlyContinue; reg export "HKCU\Software\Classes\$k" $t /y 2>$null | Out-Null; $all += "== $k`n"; if (Test-Path $t) { $all += [IO.File]::ReadAllText($t) } }; $all }
$first = Entries; Set-Content "$Keep\before.txt" $first -Encoding Unicode; foreach ($k in 'Directory', 'Drive') { reg export "HKCU\Software\Classes\$k" "$Keep\before-$k.reg" /y 2>$null | Out-Null }
$shell = New-Object -ComObject Shell.Application; $sample = "$work\sample one"
function Theirs($end) { @($shell.Windows() | Where-Object { $_.LocationURL -like "*bloody-smooth-real/$end" }) }
function Ours { @(Get-Process $name -ErrorAction SilentlyContinue | Where-Object { $_.Id -ne $script:p.Id -and $_.MainWindowTitle }) }
function Open-Folder($path) { [void][Diagnostics.Process]::Start((New-Object Diagnostics.ProcessStartInfo $path -Property @{ UseShellExecute = $true })) }
$had = @($shell.Windows() | ForEach-Object { $_.HWND })
$p = $null
try {
  Open-Folder $sample; Check 'before: Explorer opens the folder' (Until { @(Theirs 'sample%20one').Count -eq 1 }); Theirs 'sample%20one' | ForEach-Object { $_.Quit() }; Start-Sleep -Milliseconds 500
  $env:BLOODY_SMOOTH_HOME = "$work\home"; $env:BLOODY_SMOOTH_SILENT = '1'; $env:BLOODY_SMOOTH_TEST_CLASSES = 'Software\Classes'
  $p = Start-Process $Exe -PassThru; $env:BLOODY_SMOOTH_TEST_CLASSES = $null
  Check 'the switch is on for real' (Until { (Get-ItemProperty 'HKCU:\Software\Classes\Drive\shell\open\command' -ErrorAction SilentlyContinue).'(default)' -like "*$name*" }); Start-Sleep -Milliseconds 700
  Open-Folder $sample; Check 'a folder opens in ours' (Until { @(Ours | Where-Object { $_.MainWindowTitle -like '*sample one*' }).Count -eq 1 }); Check 'and not in Explorer' (@(Theirs 'sample%20one').Count -eq 0); Ours | ForEach-Object { [void]$_.CloseMainWindow() }; [void](Until { @(Ours).Count -eq 0 })
  Open-Folder 'C:\'; Check 'a drive opens in ours' (Until { @(Ours).Count -eq 1 }); Say "its title: $(@(Ours | ForEach-Object { $_.MainWindowTitle }) -join ', ')"; Ours | ForEach-Object { [void]$_.CloseMainWindow() }; [void](Until { @(Ours).Count -eq 0 })
  # A double click on a folder, as the desktop and Explorer do it
  $shell.NameSpace($work).ParseName('sample one').InvokeVerb(); Check 'so does what a double click does' (Until { @(Ours | Where-Object { $_.MainWindowTitle -like '*sample one*' }).Count -eq 1 }); Ours | ForEach-Object { [void]$_.CloseMainWindow() }; [void](Until { @(Ours).Count -eq 0 })
  # The windows in which programs ask for a file must still go into folders by themselves
  $d = New-Object Windows.Forms.OpenFileDialog; $d.InitialDirectory = $sample; $d.Title = 'Bloody Smooth test'; $script:step = 0; $script:stay = $false; $t = New-Object Windows.Forms.Timer; $t.Interval = 900
  $t.add_Tick({ $h = [W]::FindWindowW('#32770', 'Bloody Smooth test'); if ($h -eq $zero) { return }; $script:step++
    $root = [Windows.Automation.AutomationElement]::FromHandle($h); $find = { param($s) $root.FindFirst('Descendants', (New-Object Windows.Automation.PropertyCondition ([Windows.Automation.AutomationElement]::NameProperty), $s)) }
    if ($script:step -eq 2) { $i = & $find 'sample two'; if ($i) { $i.GetCurrentPattern([Windows.Automation.SelectionItemPattern]::Pattern).Select(); $i.SetFocus(); if ([W]::GetForegroundWindow() -eq $h) { [Windows.Forms.SendKeys]::SendWait('{ENTER}'); $script:sent = $true } } }
    if ($script:step -eq 4) { $script:stay = $null -ne (& $find 'deep.txt') -or $null -ne (& $find 'deep') }
    if ($script:step -ge 5) { $t.Stop(); [void][W]::PostMessageW($h, 0x10, $zero, $zero) } })
  $t.Start(); [void]$d.ShowDialog(); $t.Stop(); Say "Enter was sent: $script:sent"; Check 'a window that asks for a file goes into the folder itself' $script:stay; Check 'without one of ours' (@(Ours).Count -eq 0)
  $h = [W]::FindWindowW('BloodySmooth', 'Bloody Smooth bar'); [void][W]::PostMessageW($h, 0x10, $zero, $zero); Check 'Quit' ($p.WaitForExit(4000))
  Check 'Windows has exactly what it had' ((Entries) -ceq $first)
  Start-Sleep -Milliseconds 500; Open-Folder $sample; Check 'after: Explorer opens the folder again' (Until { @(Theirs 'sample%20one').Count -eq 1 }); Check 'and ours does not' (@(Ours).Count -eq 0); Theirs 'sample%20one' | ForEach-Object { $_.Quit() }; Start-Sleep -Milliseconds 700
} catch { Check "the test ran to its end: $_ ($($_.InvocationInfo.ScriptLineNumber))" $false } finally {
  if ($p -and -not $p.HasExited) { Stop-Process -Id $p.Id }; Ours | Stop-Process
  # Windows of Explorer that this test has opened, never one that was there before
  $shell.Windows() | Where-Object { $had -notcontains $_.HWND -and ($_.LocationURL -like '*bloody-smooth-real*' -or $_.LocationURL -eq 'file:///C:/') } | ForEach-Object { $_.Quit() }
  if ((Entries) -cne $first) {
    # Only the entries this test can have made are taken away, then what was saved is put in again.
    foreach ($k in 'Directory', 'Drive') { $o = "HKCU:\Software\Classes\$k\shell\open"; if ((Get-ItemProperty "$o\command" -ErrorAction SilentlyContinue).'(default)' -like "*$name*") { Remove-Item $o -Recurse -Force }; if (Test-Path "$Keep\before-$k.reg") { reg import "$Keep\before-$k.reg" 2>$null | Out-Null } }
    Say "put back by the test itself; as before: $((Entries) -ceq $first)"
  }
  if ((Entries) -ceq $first) { Remove-Item 'HKCU:\Software\Bloody Smooth Test Before' -Recurse -Force -ErrorAction SilentlyContinue }
  Say "left of what was kept: $(Test-Path 'HKCU:\Software\Bloody Smooth Test Before')"
  Remove-Item $work -Recurse -Force
  foreach ($v in 'BLOODY_SMOOTH_HOME', 'BLOODY_SMOOTH_SILENT', 'BLOODY_SMOOTH_TEST_CLASSES') { [Environment]::SetEnvironmentVariable($v, $null) }
}
Say "$bad failed"

# Compares Windows' own Explorer and taskbar, the original smooth-desktop (Rust) and the Blood version, in turns.
param([int]$Rounds = 10, [int]$RestSeconds = 15)
$ErrorActionPreference = 'Stop'
$r = Split-Path $PSScriptRoot
Add-Type -Path (Join-Path $PSScriptRoot 'Probe.cs') -ReferencedAssemblies System.Drawing
[Probe]::Init()
$env:SMOOTH_HOME = "$r\.tools\original\home"; $env:SMOOTH_TEST = '1'
$sample = "$r\bench\sample"; $blood = "$r\out\bloody-smooth.exe"; $orig = "$r\.tools\original\smooth-desktop.exe"
$shell = (Get-Process explorer | Sort-Object StartTime | Select-Object -First 1).Id
function Median($v) { $s = @($v | Sort-Object); $n = $s.Count; if ($n % 2) { $s[($n - 1) / 2] } else { ($s[$n / 2 - 1] + $s[$n / 2]) / 2 } }
function Mem($id) { $p = Get-CimInstance Win32_PerfRawData_PerfProc_Process -Filter "IDProcess=$id"; [pscustomobject]@{ Private = $p.PrivateBytes / 1MB; Ram = $p.WorkingSetPrivate / 1MB } }
$b = Get-CimInstance Win32_Battery
"power: status $($b.BatteryStatus) (1 = on battery), $($b.EstimatedChargeRemaining)%; load $((Get-CimInstance Win32_Processor).LoadPercentage)%"
$rows = for ($i = 0; $i -le $Rounds; $i++) {
    foreach ($a in 'Windows', 'Rust', 'Blood') {
        $png = if ($i -eq $Rounds -and $a -eq 'Windows') { "$r\out\windows-folder.png" } else { '' }
        if ($a -eq 'Windows') { $t = [Probe]::OpenFolder($sample, 1200, $png); [Probe]::CloseFolder($t); Start-Sleep -Milliseconds 200 }
        else {
            $e = if ($a -eq 'Rust') { $orig } else { $blood }
            $t = [Probe]::Open($e, "--files $sample", (Split-Path $e), 300, 1200, '')
            if (-not [Probe]::Close($t)) { Stop-Process -Id $t.Pid -Force }
        }
        if ($i) { [pscustomobject]@{ App = $a; Visible = $t.VisibleMs; Settled = $t.SettledMs; Size = "$($t.Width)x$($t.Height)" } }
    }
}
"--- folder window, $Rounds opens each: median (fastest-slowest)"
foreach ($g in $rows | Group-Object App) {
    $v = $g.Group.Visible | Measure-Object -Minimum -Maximum; $s = $g.Group.Settled | Measure-Object -Minimum -Maximum
    "{0,-8} visible {1:0} ms ({2:0}-{3:0}), finished {4:0} ms ({5:0}-{6:0}), {7}" -f $g.Name, (Median $g.Group.Visible), $v.Minimum, $v.Maximum, (Median $g.Group.Settled), $s.Minimum, $s.Maximum, $g.Group[0].Size
}
"--- memory: what three more folder windows add to Explorer"
Start-Sleep 4; $m0 = Mem $shell
$w = 1..3 | ForEach-Object { [Probe]::OpenFolder($sample, 300, '') }
Start-Sleep 5; $m3 = Mem $shell
foreach ($x in $w) { [Probe]::CloseFolder($x) }
"explorer.exe before: private {0:0.0} MB, in RAM {1:0.0} MB; each window adds {2:0.0} MB, in RAM {3:0.0} MB; windows in the same process: {4}" -f $m0.Private, $m0.Ram, (($m3.Private - $m0.Private) / 3), (($m3.Ram - $m0.Ram) / 3), (@($w | Where-Object { $_.Pid -eq $shell }).Count -eq 3)
"--- bars and our folder windows at rest, $RestSeconds s"
$run = foreach ($x in @(@('Rust folder', $orig, "--files $sample"), @('Blood folder', $blood, "--files $sample"), @('Rust bar', $orig, '--try'), @('Blood bar', $blood, ''))) {
    $o = @{ FilePath = $x[1]; WorkingDirectory = (Split-Path $x[1]); PassThru = $true }; if ($x[2]) { $o.ArgumentList = $x[2] }
    $p = Start-Process @o; $null = $p.Handle; [pscustomobject]@{ Name = $x[0]; P = $p; Mine = $true; Cpu = 0.0 }
}
$run = @($run) + [pscustomobject]@{ Name = 'Windows explorer.exe'; P = (Get-Process -Id $shell); Mine = $false; Cpu = 0.0 }
Start-Sleep 10
foreach ($x in $run) { $x.P.Refresh(); $x.Cpu = $x.P.TotalProcessorTime.TotalSeconds }
$clock = [Diagnostics.Stopwatch]::StartNew(); Start-Sleep $RestSeconds
foreach ($x in $run) {
    $x.P.Refresh(); $c = ($x.P.TotalProcessorTime.TotalSeconds - $x.Cpu) / $clock.Elapsed.TotalSeconds / [Environment]::ProcessorCount * 100; $m = Mem $x.P.Id
    "{0,-22} cpu {1:0.000} %, private {2:0.0} MB, private in RAM {3:0.0} MB" -f $x.Name, $c, $m.Private, $m.Ram
}
Start-Process $orig -ArgumentList '--quit' -Wait
foreach ($x in $run) { if ($x.Mine -and -not $x.P.HasExited) { Stop-Process -Id $x.P.Id -Force } }

# Compares the Blood prototype with the original in turns, so that changes in load hit both alike.
param([string]$New = "bloody-smooth.exe", [string]$Old, [int]$Rounds = 12, [int]$RestSeconds = 25, [switch]$Ui)
$ErrorActionPreference = 'Stop'
$r = Split-Path $PSScriptRoot
Add-Type -Path (Join-Path $PSScriptRoot 'Probe.cs') -ReferencedAssemblies System.Drawing
[Probe]::Init()
# Ours has a folder of its own too, so that it neither reads nor keeps anything of the person at the computer.
$env:BLOODY_SMOOTH_HOME = "$env:TEMP\bloody-smooth-compare"; Remove-Item $env:BLOODY_SMOOTH_HOME -Recurse -Force -ErrorAction SilentlyContinue; [void](New-Item -ItemType Directory -Force $env:BLOODY_SMOOTH_HOME)
# At the size of before, not over the whole screen as a first one, and without the pinned folders of the person here.
"1015 667 0" | Set-Content "$env:BLOODY_SMOOTH_HOME\window.txt" -Encoding ASCII; $env:BLOODY_SMOOTH_TEST_PINS = "$PSScriptRoot\pins.txt"
$env:SMOOTH_HOME = "$r\.tools\original\home"; $env:SMOOTH_TEST = '1'
$folder = "--files $r\bench\sample"
$blood = "$r\out\$New"; $orig = "$r\.tools\original\smooth-desktop.exe"
$apps = @(
    @{ Name = 'Original';           Exe = $orig;  Warp = '';  Bar = '--try' },
    @{ Name = 'Blood, ui library';  Exe = "$r\out\bloody-smooth-ui.exe"; Warp = '1'; Bar = '' },
    @{ Name = 'Blood, new layer';   Exe = $blood; Warp = '';  Bar = '' })
# An older one of ours can take part too.
if ($Old) { $apps = @($apps[0], $apps[1], @{ Name = "Blood, $Old"; Exe = "$r\out\$Old"; Warp = ''; Bar = '' }, $apps[2]) }
if (-not $Ui) { $apps = @($apps | Where-Object { $_.Name -ne 'Blood, ui library' }) }
function Median($v) { $s = @($v | Sort-Object); $n = $s.Count; if ($n % 2) { $s[($n - 1) / 2] } else { ($s[$n / 2 - 1] + $s[$n / 2]) / 2 } }
$b = Get-CimInstance Win32_Battery
"power: status $($b.BatteryStatus) (1 = on battery), $($b.EstimatedChargeRemaining)%; load $((Get-CimInstance Win32_Processor).LoadPercentage)%"
$rows = for ($i = 0; $i -le $Rounds; $i++) {
    foreach ($a in $apps) {
        $env:BLOOD_UI_PREFER_WARP = $a.Warp
        $t = [Probe]::Open($a.Exe, $folder, (Split-Path $a.Exe), 300, 600, $null)
        if (-not [Probe]::Close($t)) { Stop-Process -Id $t.Pid -Force }
        # Round 0 warms the disk cache and is not counted.
        if ($i) { [pscustomobject]@{ App = $a.Name; Visible = $t.VisibleMs; Settled = $t.SettledMs } }
    }
}
"--- folder window, $Rounds opens each: median (fastest-slowest)"
foreach ($g in $rows | Group-Object App) {
    $v = $g.Group.Visible | Measure-Object -Minimum -Maximum; $s = $g.Group.Settled | Measure-Object -Minimum -Maximum
    "{0,-22} visible {1:0} ms ({2:0}-{3:0}), finished {4:0} ms ({5:0}-{6:0})" -f $g.Name, (Median $g.Group.Visible), $v.Minimum, $v.Maximum, (Median $g.Group.Settled), $s.Minimum, $s.Maximum
}
"--- at rest, $RestSeconds s"
$run = foreach ($a in $apps) { foreach ($k in 'folder', 'bar') {
    $env:BLOOD_UI_PREFER_WARP = $a.Warp
    $text = if ($k -eq 'bar') { $a.Bar } else { $folder }
    $o = @{ FilePath = $a.Exe; WorkingDirectory = (Split-Path $a.Exe); PassThru = $true }; if ($text) { $o.ArgumentList = $text }
    $p = Start-Process @o; $null = $p.Handle
    [pscustomobject]@{ App = $a.Name; Part = $k; P = $p; Cpu = 0.0 }
} }
Start-Sleep 12
foreach ($x in $run) { $x.P.Refresh(); $x.Cpu = $x.P.TotalProcessorTime.TotalSeconds }
$w = [Diagnostics.Stopwatch]::StartNew(); Start-Sleep $RestSeconds
foreach ($x in $run) {
    $x.P.Refresh(); $c = ($x.P.TotalProcessorTime.TotalSeconds - $x.Cpu) / $w.Elapsed.TotalSeconds / [Environment]::ProcessorCount * 100
    $ws = (Get-CimInstance Win32_PerfRawData_PerfProc_Process -Filter "IDProcess=$($x.P.Id)").WorkingSetPrivate / 1MB
    "{0,-22} {1,-6} cpu {2:0.000} %, private {3:0.0} MB, private in RAM {4:0.0} MB" -f $x.App, $x.Part, $c, ($x.P.PrivateMemorySize64 / 1MB), $ws
}
Start-Process $orig -ArgumentList '--quit' -Wait
foreach ($x in $run) { if (-not $x.P.HasExited) { Stop-Process -Id $x.P.Id -Force } }
"program file: original $([math]::Round((Get-Item $orig).Length/1MB,1)) MB, Blood $([math]::Round((Get-Item $blood).Length/1MB,2)) MB"

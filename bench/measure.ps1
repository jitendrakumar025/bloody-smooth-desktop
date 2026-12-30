# Measures how long a folder window takes to open, and what an app costs at rest.
# Usage: measure.ps1 -Mode open|rest -Exe <path> -Arguments <text> [-Runs n] [-Seconds n]
param([string]$Mode = 'open', [string]$Exe, [string]$Arguments = '', [int]$Runs = 10, [int]$Seconds = 20, [int]$Warmup = 5, [int]$MinWidth = 300, [switch]$Leave)
$ErrorActionPreference = 'Stop'
Add-Type -Path (Join-Path $PSScriptRoot 'Probe.cs') -ReferencedAssemblies System.Drawing
[Probe]::Init()
$dir = Split-Path $Exe
function Median($v) { $s = @($v | Sort-Object); $n = $s.Count; if ($n % 2) { $s[($n - 1) / 2] } else { ($s[$n / 2 - 1] + $s[$n / 2]) / 2 } }
if ($Mode -eq 'open') {
    $all = for ($i = 0; $i -le $Runs; $i++) {
        $t = [Probe]::Open($Exe, $Arguments, $dir, $MinWidth, 900, $null)
        $closed = [Probe]::Close($t)
        if (-not $closed) { Stop-Process -Id $t.Pid -Force -ErrorAction SilentlyContinue }
        # The first start reads the file from disk, so it is shown but not counted.
        [pscustomobject]@{ Run = $i; Visible = [math]::Round($t.VisibleMs); Settled = [math]::Round($t.SettledMs); Size = "$($t.Width)x$($t.Height)"; Frames = $t.Frames; ClosedItself = $closed }
        Start-Sleep -Milliseconds 300
    }
    $all | Format-Table | Out-String
    $c = $all | Where-Object { $_.Run -gt 0 }
    "median visible $(Median $c.Visible) ms, median settled $(Median $c.Settled) ms, runs $(@($c).Count)"
} else {
    $p = Start-Process $Exe -ArgumentList $Arguments -WorkingDirectory $dir -PassThru
    Start-Sleep -Seconds $Warmup
    $kids = @(Get-CimInstance Win32_Process -Filter "ParentProcessId=$($p.Id)" | Select-Object -ExpandProperty ProcessId)
    $ids = [int[]](@($p.Id) + $kids)
    $a = [Probe]::CpuSeconds($ids); $sw = [Diagnostics.Stopwatch]::StartNew()
    Start-Sleep -Seconds $Seconds
    $cpu = ([Probe]::CpuSeconds($ids) - $a) / $sw.Elapsed.TotalSeconds / [Environment]::ProcessorCount * 100
    foreach ($id in $ids) {
        $q = Get-Process -Id $id
        $pws = (Get-CimInstance Win32_PerfRawData_PerfProc_Process -Filter "IDProcess=$id").WorkingSetPrivate
        "pid $id $($q.ProcessName): private $([math]::Round($q.PrivateMemorySize64/1MB,1)) MB, private working set $([math]::Round($pws/1MB,1)) MB, threads $($q.Threads.Count)"
    }
    "cpu at rest $([math]::Round($cpu,3)) % of the whole computer over $Seconds s"
    if (-not $Leave) { foreach ($id in $ids) { Stop-Process -Id $id -Force -ErrorAction SilentlyContinue } }
}

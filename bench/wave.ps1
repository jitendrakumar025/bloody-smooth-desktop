# Processor use of the bar while music plays, with a silent player of our own. -Exe is the bar.
param([string]$Exe, [int]$Seconds = 25)
$log = Join-Path $env:TEMP 'bloody-smooth-wave.txt'; $env:BLOODY_SMOOTH_HOME = Join-Path $env:TEMP 'bloody-smooth-wave-home'
$player = Start-Process powershell -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$PSScriptRoot\test_player.ps1`" -Log `"$log`"" -WindowStyle Hidden -PassThru
$p = Start-Process $Exe -PassThru; Start-Sleep 8
$a = $p.TotalProcessorTime.TotalMilliseconds; $c = [Diagnostics.Stopwatch]::StartNew(); Start-Sleep $Seconds; $p.Refresh()
"{0:0.000} % of the processor, private {1:0.0} MB" -f (($p.TotalProcessorTime.TotalMilliseconds - $a) / $c.Elapsed.TotalMilliseconds / [Environment]::ProcessorCount * 100), ($p.PrivateMemorySize64 / 1MB)
Stop-Process -Id $p.Id; if (-not $player.HasExited) { Stop-Process -Id $player.Id }

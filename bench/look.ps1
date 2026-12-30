# Opens a program once, saves a picture of its own window, prints timing and memory, and closes it.
param([string]$Exe, [string]$Arguments = '', [string]$Png, [int]$WatchMs = 1500)
Add-Type -Path (Join-Path $PSScriptRoot 'Probe.cs') -ReferencedAssemblies System.Drawing
[Probe]::Init()
$t = [Probe]::Open($Exe, $Arguments, (Split-Path $Exe), 300, $WatchMs, $Png)
$p = Get-Process -Id $t.Pid -ErrorAction SilentlyContinue
"visible $([math]::Round($t.VisibleMs)) ms, settled $([math]::Round($t.SettledMs)) ms, $($t.Width)x$($t.Height), frames $($t.Frames), private $([math]::Round($p.PrivateMemorySize64/1MB,1)) MB"
if (-not [Probe]::Close($t)) { Stop-Process -Id $t.Pid -Force }

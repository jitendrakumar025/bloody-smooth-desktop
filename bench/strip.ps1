# The row of islands from up to three pictures, below each other, and the panel of one.
param([string]$Dir, [string[]]$Rows, [string]$Panel, [string]$Out)
Add-Type -AssemblyName System.Drawing
$b = New-Object System.Drawing.Bitmap 1500, 1300; $g = [System.Drawing.Graphics]::FromImage($b); $i = 0
foreach ($n in $Rows) { $s = New-Object System.Drawing.Bitmap "$Dir\$n.png"; $g.DrawImage($s, (New-Object System.Drawing.Rectangle 0, ($i * 90), 1500, 90), 400, 930, 1500, 90, 'Pixel'); $s.Dispose(); $i++ }
if ($Panel) { $s = New-Object System.Drawing.Bitmap "$Dir\$Panel.png"; $g.DrawImage($s, (New-Object System.Drawing.Rectangle 0, 280, 900, 1020), 1000, 0, 900, 1020, 'Pixel'); $s.Dispose() }
$b.Save("$Dir\$Out.png")

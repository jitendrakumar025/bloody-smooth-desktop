# Puts parts of several pictures beside each other: -Names a,b -Crop x,y,w,h
param([string]$Dir, [string[]]$Names, [int[]]$Crop, [string]$Out)
Add-Type -AssemblyName System.Drawing
$b = New-Object System.Drawing.Bitmap ($Crop[2] * $Names.Count), $Crop[3]; $g = [System.Drawing.Graphics]::FromImage($b)
for ($i = 0; $i -lt $Names.Count; $i++) { $s = New-Object System.Drawing.Bitmap "$Dir\$($Names[$i]).png"; $g.DrawImage($s, (New-Object System.Drawing.Rectangle ($i * $Crop[2]), 0, $Crop[2], $Crop[3]), $Crop[0], $Crop[1], $Crop[2], $Crop[3], 'Pixel'); $s.Dispose() }
$b.Save("$Dir\$Out.png")

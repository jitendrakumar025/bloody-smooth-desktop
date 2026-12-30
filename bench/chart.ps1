# Draws the picture of the README that compares speed and memory. The numbers come from compare.ps1: chart.ps1 -Out file.
param([string]$Out, [string]$Ours = 'Bloody Smooth 0.31.0 (Blood)', [string]$Theirs = 'smooth-desktop 1.0.0 (Rust)',
  [string]$Under = 'Median of 10 starts, taken in turns on one laptop (Intel Core i5-1235U, 16 GB, Windows 11). Private memory at rest. Lower is better.')
$rows = @(
  @('Folder window appears', 89, 378, 'ms'), @('Folder window finished', 215, 463, 'ms'),
  @('Memory of the bar', 16.8, 30.7, 'MB'), @('Memory of a folder window', 9.0, 11.7, 'MB'), @('Size of the program', 2.4, 10.3, 'MB'))
Add-Type -AssemblyName System.Drawing
$W = 1600; $H = 1010; $b = New-Object Drawing.Bitmap $W, $H; $g = [Drawing.Graphics]::FromImage($b); $g.SmoothingMode = 'AntiAlias'; $g.TextRenderingHint = 'AntiAlias'
function Ink($r, $v, $l, $a = 255) { New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb($a, $r, $v, $l)) }
function New-Type($size, $bold) { New-Object Drawing.Font 'Segoe UI', $size, $(if ($bold) { [Drawing.FontStyle]::Bold } else { [Drawing.FontStyle]::Regular }), ([Drawing.GraphicsUnit]::Pixel) }
function Round($brush, $x, $y, $w, $h, $r) { $p = New-Object Drawing.Drawing2D.GraphicsPath; $d = 2 * $r; $p.AddArc($x, $y, $d, $d, 180, 90); $p.AddArc($x + $w - $d, $y, $d, $d, 270, 90); $p.AddArc($x + $w - $d, $y + $h - $d, $d, $d, 0, 90); $p.AddArc($x, $y + $h - $d, $d, $d, 90, 90); $p.CloseFigure(); $g.FillPath($brush, $p) }
$text = Ink 244 240 243; $soft = Ink 176 166 176; $red = Ink 255 112 130; $grey = Ink 122 112 128; $c = [Globalization.CultureInfo]::InvariantCulture
Round (Ink 27 18 28) 0 0 $W $H 36
$g.DrawString('Speed and memory', (New-Type 50 $true), $text, 56, 40)
Round $red 64 128 26 26 7; $g.DrawString($Ours, (New-Type 28 $false), $text, 100, 121)
Round $grey 560 128 26 26 7; $g.DrawString($Theirs, (New-Type 28 $false), $text, 596, 121)
$y = 204
foreach ($r in $rows) {
  $most = [math]::Max($r[1], $r[2]); $wide = 830
  $g.DrawString($r[0], (New-Type 31 $false), $text, 58, $y + 20)
  $n = 0; foreach ($v in $r[1], $r[2]) {
    $long = [math]::Max(16, $wide * $v / $most); Round $(if ($n) { $grey } else { $red }) 520 ($y + 44 * $n) $long 36 8
    $g.DrawString("$(([double]$v).ToString($(if ($r[3] -eq 'ms') { '0' } else { '0.0' }), $c)) $($r[3])", (New-Type 28 (-not $n)), $(if ($n) { $soft } else { $text }), (520 + $long + 12), ($y - 1 + 44 * $n)); $n++
  }
  $y += 138
}
$g.DrawString($Under, (New-Type 22 $false), $soft, (New-Object Drawing.RectangleF 58, ($H - 106), ($W - 116), 80))
$b.Save($Out)

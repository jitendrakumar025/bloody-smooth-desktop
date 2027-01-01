# Tries updates with sample releases, without GitHub and without the mouse. -Old and -New are two versions, -Bad one that says
# the right version but whose bar never comes; without it that case is left out. Each case has a folder and settings of its own; they run side by side.
param([string]$Old, [string]$New, [string]$Bad, [string]$Work, [string]$Version = '0.31.0')
$script:failed = 0
function Check($what, $ok) { if ($ok) { "ok    $what" } else { "FAIL  $what"; $script:failed++ } }
function Sum($f) { (Get-FileHash $f -Algorithm SHA256).Hash.ToLower() }
function Release($dir, $file, $sum, $size, $url) {
  [void](New-Item -ItemType Directory -Force $dir); Copy-Item $file "$dir\bloody-smooth.exe"
  $u = $(if ($url) { $url } else { "https://github.com/jitendrakumar025/bloody-smooth-desktop/releases/download/v$Version/bloody-smooth.exe" })
  "{`"tag_name`":`"v$Version`",`"assets`":[{`"name`":`"notes.txt`",`"size`":5,`"digest`":null,`"browser_download_url`":`"x`"},{`"name`": `"bloody-smooth.exe`",`"uploader`":{`"login`":`"ada`"},`"size`":$size,`"digest`":`"sha256:$sum`",`"browser_download_url`":`"$u`"}],`"body`":`"A \`"name\`":\`"bloody-smooth.exe\`" in the notes`"}" | Set-Content "$dir\latest.json" -Encoding ASCII
}
if (Test-Path $Work) { Remove-Item -LiteralPath $Work -Recurse -Force }
$cases = 'good', 'damaged', 'short', 'stranger', 'dead', 'off' | Where-Object { $Bad -or $_ -ne 'dead' }; $run = @{}
foreach ($c in $cases) {
  $d = "$Work\$c"; [void](New-Item -ItemType Directory -Force "$d\app", "$d\home"); Copy-Item $Old "$d\app\my bar.exe"
  # The keys stay with the person at the computer.
  "win_key=0`nalt_tab=0`nalt_space=0`nwin_v=0`nvolume_keys=0`nwin_e=0`nown_tasks=0`nupdates=$([int]($c -ne 'off'))" | Set-Content "$d\home\settings.txt" -Encoding ASCII
  $f = $(if ($c -eq 'dead') { $Bad } else { $New }); $s = Sum $f; $n = (Get-Item $f).Length
  switch ($c) {
    'damaged' { Release "$d\web" $f $s.Replace($s[0], $(if ($s[0] -eq '0') { '1' } else { '0' })) $n }
    'short' { Release "$d\web" $f $s $n; $b = [IO.File]::ReadAllBytes($f); [IO.File]::WriteAllBytes("$d\web\bloody-smooth.exe", $b[0..($n / 2)]) }
    'stranger' { Release "$d\web" $f $s $n 'https://github.com/somebody/else/releases/download/v1/bloody-smooth.exe' }
    default { Release "$d\web" $f $s $n }
  }
  $env:BLOODY_SMOOTH_HOME = "$d\home"; $env:BLOODY_SMOOTH_TEST_RELEASE = "$d\web\latest.json"; $env:BLOODY_SMOOTH_TEST_IDLE = '0'
  $run[$c] = Start-Process "$d\app\my bar.exe" -PassThru
}
function Of($c) { @(Get-Process | Where-Object { $_.Path -like "$Work\$c\app\*" }) }
try {
  $end = (Get-Date).AddSeconds(100); $was = Sum $Old; $is = Sum $New
  # The two that change something, then a moment for the rest.
  while ((Get-Date) -lt $end -and -not ((Sum "$Work\good\app\my bar.exe") -eq $is -and (-not $Bad -or (Test-Path "$Work\dead\home\update.txt")))) { Start-Sleep -Milliseconds 700 }
  Start-Sleep 7
  Check 'the good one is in place' ((Sum "$Work\good\app\my bar.exe") -eq $is)
  Check 'the old bar ended and one new one runs' ($run.good.HasExited -and (Of 'good').Count -eq 1)
  if ($Bad) {
  Check 'the one that does not start is gone again' ((Sum "$Work\dead\app\my bar.exe") -eq $was); Check 'the old bar runs once more' ($run.dead.HasExited -and (Of 'dead').Count -eq 1)
  Check "and its version is remembered ($(Get-Content "$Work\dead\home\update.txt" -ErrorAction SilentlyContinue))" ((Get-Content "$Work\dead\home\update.txt" -ErrorAction SilentlyContinue) -eq [string]([version]$Version).ForEach({ $_.Major * 1000000 + $_.Minor * 1000 + $_.Build }))
  }
  foreach ($c in 'damaged', 'short', 'stranger', 'off') { Check "$c`: nothing changed" ((Sum "$Work\$c\app\my bar.exe") -eq $was -and -not $run[$c].HasExited -and (Get-ChildItem "$Work\$c\app").Count -eq 1) }
  foreach ($c in $cases | Where-Object { $_ -in 'good', 'dead' }) { "$c`: " + ((Get-ChildItem "$Work\$c\app").Name -join ', ') }
} finally { foreach ($c in $cases) { Of $c | Stop-Process -Force } }
"$script:failed failed"

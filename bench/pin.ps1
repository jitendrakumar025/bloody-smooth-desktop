# Looks at pinned shortcuts of this program on the Windows taskbar. With -Remove, asks Windows to unpin the one with that name.
# Run it in a normal terminal: a program started from another app may see a private copy of these places.
param([string]$Remove)
$dir = "$env:APPDATA\Microsoft\Internet Explorer\Quick Launch\User Pinned\TaskBar"
$folder = (New-Object -ComObject Shell.Application).Namespace($dir)
foreach ($i in $folder.Items()) {
  if ($i.Path -notmatch 'smooth') { continue }
  "$($i.Name) > $($i.GetLink.Path)"
  $v = @($i.Verbs() | Where-Object { $_.Name -match 'taskbar' }); 'verbs: ' + (($v | ForEach-Object { $_.Name }) -join ', ')
  if ($Remove -and $i.Name -eq $Remove) { $i.InvokeVerb('taskbarunpin'); Start-Sleep 2; "still there: $(Test-Path $i.Path)" }
}
Get-ItemProperty 'HKCU:\Software\Classes\Local Settings\Software\Microsoft\Windows\Shell\MuiCache' | ForEach-Object { $_.PSObject.Properties } | Where-Object { $_.Name -match '\\out\\(release\\)?bloody-smooth\.exe' } | ForEach-Object { "$($_.Name) = $($_.Value)" }
$t = (Get-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\Taskband').Favorites
"in the list of the taskbar: $([Text.Encoding]::Unicode.GetString($t).Contains('bloody-smooth-g') -or [Text.Encoding]::Unicode.GetString($t, 1, $t.Length - 2).Contains('bloody-smooth-g'))"

# Takes the texts and the picture that the test scripts copied out of Windows' clipboard list, and nothing else. Only prints counts.
Add-Type -AssemblyName System.Runtime.WindowsRuntime, System.Drawing
$null = [Windows.ApplicationModel.DataTransfer.Clipboard, Windows.ApplicationModel.DataTransfer, ContentType = WindowsRuntime]
$null = [Windows.Storage.Streams.IRandomAccessStreamWithContentType, Windows.Storage.Streams, ContentType = WindowsRuntime]
$as = @([System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object { $_.Name -eq 'AsTask' -and $_.IsGenericMethod -and $_.GetParameters().Count -eq 1 -and $_.GetParameters()[0].ParameterType.Name -like 'IAsyncOperation*1' })[0]
function Wait-For($op, $type) { $t = $as.MakeGenericMethod($type).Invoke($null, @($op)); if ($t.Wait(3000)) { $t.Result } }
# PowerShell cannot pick this one by itself.
$read = @([System.IO.WindowsRuntimeStreamExtensions].GetMethods() | Where-Object { $_.Name -eq 'AsStreamForRead' -and $_.GetParameters().Count -eq 1 })[0]
$own = 'first copy', 'second copy', 'Meet at the north entrance, 13:00', 'https://www.rust-lang.org/learn', '#2f7cf6', 'hidden-word', '144'
$r = Wait-For ([Windows.ApplicationModel.DataTransfer.Clipboard]::GetHistoryItemsAsync()) ([Windows.ApplicationModel.DataTransfer.ClipboardHistoryItemsResult])
$all = 0; $texts = 0; $pictures = 0
foreach ($i in $r.Items) {
  $all++
  if ($i.Content.Contains('Text')) {
    $t = Wait-For ($i.Content.GetTextAsync()) ([string])
    if ($own -ccontains $t -or ($t -and $t.StartsWith('The harbour office opens at eight. Bring the blue folder and the two keys.'))) { if ([Windows.ApplicationModel.DataTransfer.Clipboard]::DeleteItemFromHistory($i)) { $texts++ } }
  } elseif ($i.Content.Contains('Bitmap')) {
    $ref = Wait-For ($i.Content.GetBitmapAsync()) ([Windows.Storage.Streams.RandomAccessStreamReference])
    $s = if ($ref) { Wait-For ($ref.OpenReadAsync()) ([Windows.Storage.Streams.IRandomAccessStreamWithContentType]) }
    if (-not $s) { continue }
    $b = New-Object System.Drawing.Bitmap ($read.Invoke($null, @($s)))
    # The test picture: its size, and the gold circle in it.
    if ($b.Width -eq 1200 -and $b.Height -eq 750 -and $b.GetPixel(850, 250).ToArgb() -eq [System.Drawing.Color]::Gold.ToArgb()) { if ([Windows.ApplicationModel.DataTransfer.Clipboard]::DeleteItemFromHistory($i)) { $pictures++ } }
    $b.Dispose()
  }
}
"in the list: $all, taken out: $texts texts, $pictures pictures"

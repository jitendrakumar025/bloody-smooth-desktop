# A silent player for the test: tells Windows a made-up title and writes down whether it plays.
param([string]$Log, [int]$Seconds = 60, [switch]$Cover, [string]$Title = 'Test Song', [string]$Artist = 'Test Artist')
[void][Windows.Media.Playback.MediaPlayer, Windows.Media, ContentType = WindowsRuntime]
[void][Windows.Media.Core.MediaSource, Windows.Media, ContentType = WindowsRuntime]
$wav = Join-Path $env:TEMP 'bloody-smooth-silence.wav'
$n = 8000 * 90; $m = New-Object IO.MemoryStream; $w = New-Object IO.BinaryWriter $m
$w.Write([Text.Encoding]::ASCII.GetBytes('RIFF')); $w.Write([int](36 + $n)); $w.Write([Text.Encoding]::ASCII.GetBytes('WAVEfmt ')); $w.Write(16); $w.Write([int16]1); $w.Write([int16]1); $w.Write(8000); $w.Write(8000); $w.Write([int16]1); $w.Write([int16]8)
$w.Write([Text.Encoding]::ASCII.GetBytes('data')); $w.Write([int]$n); $w.Write([byte[]](,[byte]128 * $n)); [IO.File]::WriteAllBytes($wav, $m.ToArray())
$p = New-Object Windows.Media.Playback.MediaPlayer
$item = New-Object Windows.Media.Playback.MediaPlaybackItem ([Windows.Media.Core.MediaSource]::CreateFromUri([Uri]$wav))
$d = $item.GetDisplayProperties(); $d.Type = 1; $d.MusicProperties.Title = $Title; $d.MusicProperties.Artist = $Artist; if ($Cover) {
  Add-Type -AssemblyName System.Drawing, System.Runtime.WindowsRuntime
  [void][Windows.Storage.Streams.RandomAccessStreamReference, Windows.Storage.Streams, ContentType = WindowsRuntime]
  $b = New-Object Drawing.Bitmap 300, 200; $g = [Drawing.Graphics]::FromImage($b); $r = New-Object Drawing.Rectangle 0, 0, 300, 200
  $g.FillRectangle((New-Object Drawing.Drawing2D.LinearGradientBrush $r, ([Drawing.Color]::Orange), ([Drawing.Color]::Teal), 45), $r)
  $path = Join-Path $env:TEMP 'bloody-smooth-cover.png'; $b.Save($path, [Drawing.Imaging.ImageFormat]::Png)
  [void][Windows.Storage.StorageFile, Windows.Storage, ContentType = WindowsRuntime]
  $wait = [WindowsRuntimeSystemExtensions].GetMethods() | Where-Object { $_.Name -eq 'AsTask' -and $_.GetParameters().Count -eq 1 -and $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1' } | Select-Object -First 1
  $task = $wait.MakeGenericMethod([Windows.Storage.StorageFile]).Invoke($null, @([Windows.Storage.StorageFile]::GetFileFromPathAsync($path))); [void]$task.Wait(5000)
  $d.Thumbnail = [Windows.Storage.Streams.RandomAccessStreamReference]::CreateFromFile($task.Result)
}
$item.ApplyDisplayProperties($d)
$p.Source = $item; $p.Play()
$e = (Get-Date).AddSeconds($Seconds)
while ((Get-Date) -lt $e) { "$($p.PlaybackSession.PlaybackState)" | Set-Content $Log; Start-Sleep -Milliseconds 150 }

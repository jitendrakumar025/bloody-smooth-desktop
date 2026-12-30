# Shows a made-up notification as Windows PowerShell and takes it away again after some seconds.
param([string]$Title = 'Test shop', [string]$Text = 'Your verification code is 482913', [int]$Seconds = 6)
[void][Windows.UI.Notifications.ToastNotificationManager, Windows.UI.Notifications, ContentType = WindowsRuntime]
[void][Windows.Data.Xml.Dom.XmlDocument, Windows.Data.Xml.Dom, ContentType = WindowsRuntime]
$id = '{1AC14E77-02E7-4E5D-B744-2EB1AE5198B7}\WindowsPowerShell\v1.0\powershell.exe'
$x = New-Object Windows.Data.Xml.Dom.XmlDocument
$x.LoadXml("<toast><visual><binding template='ToastGeneric'><text>$Title</text><text>$Text</text></binding></visual><audio silent='true'/></toast>")
$t = New-Object Windows.UI.Notifications.ToastNotification $x; $t.Tag = 'blood-test'; $t.Group = 'blood-test'
[Windows.UI.Notifications.ToastNotificationManager]::CreateToastNotifier($id).Show($t)
"sent $(Get-Date -Format HH:mm:ss.f)"; Start-Sleep $Seconds
[Windows.UI.Notifications.ToastNotificationManager]::History.Remove('blood-test', 'blood-test', $id)

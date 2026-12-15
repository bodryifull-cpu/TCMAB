$msi = 'D:\CopySAB\src\installer\publish\TCMAB-0.1.0-x64.msi'
$wi = New-Object -ComObject WindowsInstaller.Installer
$db = $wi.GetType().InvokeMember('OpenDatabase','InvokeMethod',$null,$wi,@($msi,0))
$v = $db.GetType().InvokeMember('OpenView','InvokeMethod',$null,$db,@('SELECT FileName FROM File'))
$v.GetType().InvokeMember('Execute','InvokeMethod',$null,$v,$null)
$found = $false
while ($r = $v.GetType().InvokeMember('Fetch','InvokeMethod',$null,$v,$null)) {
    $found = $true
    $vals = 1..1 | ForEach-Object { $r.GetType().InvokeMember('StringData','GetProperty',$null,$r,$_) }
    Write-Host ($vals -join ' | ')
}
if (-not $found) { Write-Host 'REGISTRY TABLE EMPTY' }

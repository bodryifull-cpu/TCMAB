$msi = 'D:\CopySAB\src\installer\publish\TCMAB-0.2.2-x64.msi'
$wi = New-Object -ComObject WindowsInstaller.Installer
$db = $wi.GetType().InvokeMember('OpenDatabase','InvokeMethod',$null,$wi,@($msi,0))
$v = $db.GetType().InvokeMember('OpenView','InvokeMethod',$null,$db,@('SELECT Action, Condition, Sequence FROM InstallExecuteSequence ORDER BY Sequence'))
$v.GetType().InvokeMember('Execute','InvokeMethod',$null,$v,$null)
while ($r = $v.GetType().InvokeMember('Fetch','InvokeMethod',$null,$v,$null)) {
    $a = $r.GetType().InvokeMember('StringData','GetProperty',$null,$r,1)
    if ($a -like '*TCMAB*') {
        $c = $r.GetType().InvokeMember('StringData','GetProperty',$null,$r,2)
        $s = $r.GetType().InvokeMember('IntegerData','GetProperty',$null,$r,3)
        Write-Host "$s | $a | $c"
    }
}

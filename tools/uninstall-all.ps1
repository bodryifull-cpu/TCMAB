$pcs = Get-ChildItem 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall' |
    Where-Object { (Get-ItemProperty $_.PSPath).DisplayName -like '*TCMAB*' } |
    ForEach-Object { $_.PSChildName }
foreach ($pc in $pcs) {
    Write-Host "Removing $pc"
    Start-Process msiexec -ArgumentList "/x `"$pc`" /qn /l*v `"$env:TEMP\tcmab_rm_$($pc.Trim('{}')).log`"" -Wait
}
Write-Host "Done. Remaining:"
(Get-ChildItem 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall' |
    Where-Object { (Get-ItemProperty $_.PSPath).DisplayName -like '*TCMAB*' }).Count

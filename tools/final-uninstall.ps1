$pc = (Get-ChildItem 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall' |
    Where-Object { (Get-ItemProperty $_.PSPath).DisplayName -like '*TCMAB*' } |
    Select-Object -First 1 -ExpandProperty PSChildName)
if ($pc) {
    msiexec /x "$pc" /qn /l*v "$env:TEMP\tcmab_final_uninstall.log"
} else {
    Write-Host "TCMAB not installed"
}
Start-Sleep 10

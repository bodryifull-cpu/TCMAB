msiexec /i "D:\CopySAB\src\installer\publish\TCMAB-0.2.2-x64.msi" /qn /l*v "$env:TEMP\tcmab_final_install.log"
Start-Sleep 20
$pc = (Get-ChildItem 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall' |
    Where-Object { (Get-ItemProperty $_.PSPath).DisplayName -like '*TCMAB*' } |
    Select-Object -First 1 -ExpandProperty PSChildName)
if ($pc) {
    msiexec /x "$pc" /qn /l*v "$env:TEMP\tcmab_final_uninstall.log"
}
Start-Sleep 10

Get-WinEvent -FilterHashtable @{LogName='Application'; ProviderName='Application Error'} -MaxEvents 3 | ForEach-Object {
    ($_.Message -split "`n") | Select-Object -First 12
    '---'
}

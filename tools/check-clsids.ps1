$clsids = @('{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}', '{51668040-5e31-4023-bbe3-149163bd80f1}')
foreach ($c in $clsids) {
    foreach ($root in @('HKLM:\SOFTWARE\Classes\CLSID', 'HKCU:\Software\Classes\CLSID', 'HKLM:\SOFTWARE\Classes\WOW6432Node\CLSID')) {
        $p = "$root\$c\InprocServer32"
        if (Test-Path $p) {
            $v = (Get-ItemProperty -LiteralPath $p -Name '(default)' -ErrorAction SilentlyContinue).'(default)'
            Write-Host "$p => [$v]"
        }
    }
}

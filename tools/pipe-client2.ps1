param([Parameter(Mandatory=$true)][string]$Json)

$pipe = New-Object System.IO.Pipes.NamedPipeClientStream('.', 'CopySAB_v1', [System.IO.Pipes.PipeDirection]::InOut)
$pipe.Connect(3000)
Write-Host "connected: $($pipe.IsConnected)"

$bytes = [System.Text.Encoding]::UTF8.GetBytes($Json)
$frame = New-Object byte[] (4 + $bytes.Length)
[Array]::Copy([BitConverter]::GetBytes([uint32]$bytes.Length), 0, $frame, 0, 4)
[Array]::Copy($bytes, 0, $frame, 4, $bytes.Length)
$pipe.Write($frame, 0, $frame.Length)
$pipe.Flush()
Write-Host "sent $($frame.Length) bytes"

$pipe.ReadTimeout = 5000
try {
    $lenBuf = New-Object byte[] 4
    $n = $pipe.Read($lenBuf, 0, 4)
    Write-Host "read $n length bytes: $([BitConverter]::ToString($lenBuf))"
    $respLen = [BitConverter]::ToUInt32($lenBuf, 0)
    $respBuf = New-Object byte[] $respLen
    $total = 0
    while ($total -lt $respLen) { $total += $pipe.Read($respBuf, $total, $respLen - $total) }
    Write-Host "RESPONSE: $([System.Text.Encoding]::UTF8.GetString($respBuf))"
} catch {
    Write-Host "READ ERROR: $($_.Exception.InnerException.Message)$($_.Exception.Message)"
}
$pipe.Dispose()

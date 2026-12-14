param(
    [Parameter(Mandatory=$true)][string]$Json
)
$pipe = New-Object System.IO.Pipes.NamedPipeClientStream('.', 'CopySAB_v1', [System.IO.Pipes.PipeDirection]::InOut)
$pipe.Connect(3000)
$bytes = [System.Text.Encoding]::UTF8.GetBytes($Json)
$len = [BitConverter]::GetBytes([uint32]$bytes.Length)
$pipe.Write($len, 0, 4)
$pipe.Write($bytes, 0, $bytes.Length)
$pipe.Flush()
$lenBuf = New-Object byte[] 4
$read = 0
while ($read -lt 4) { $read += $pipe.Read($lenBuf, $read, 4 - $read) }
$respLen = [BitConverter]::ToUInt32($lenBuf, 0)
$respBuf = New-Object byte[] $respLen
$read = 0
while ($read -lt $respLen) { $read += $pipe.Read($respBuf, $read, $respLen - $read) }
$pipe.Dispose()
[System.Text.Encoding]::UTF8.GetString($respBuf)

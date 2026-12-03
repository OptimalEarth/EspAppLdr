param(
    [Parameter(Mandatory = $true)][string]$Port,
    [Parameter(Mandatory = $true)][string]$Path,
    [switch]$Private,
    [switch]$Replace
)

$ErrorActionPreference = 'Stop'
$target = '/setup.cfg'
$startCommand = 'uploadsetup'
if ($Private) {
    $target = '/setup.private.cfg'
    $startCommand = 'uploadprivate'
}
$filePath = (Resolve-Path -LiteralPath $Path).ProviderPath
$bytes = [System.IO.File]::ReadAllBytes($filePath)
if ($bytes.Length -eq 0 -or $bytes.Length -gt 16384) {
    throw 'setup.cfg must be 1 through 16384 bytes.'
}
$sha = [System.Security.Cryptography.SHA256]::Create()
try {
    $digest = [System.BitConverter]::ToString($sha.ComputeHash($bytes)).Replace('-', '').ToLowerInvariant()
} finally {
    $sha.Dispose()
}

$serial = [System.IO.Ports.SerialPort]::new($Port, 115200)
$serial.NewLine = "`n"
$serial.ReadTimeout = 1000
$serial.WriteTimeout = 3000
$serial.DtrEnable = $false
$serial.RtsEnable = $false

function Send-SetupFrame([string]$Frame, [string]$Expected) {
    $serial.WriteLine($Frame)
    $timer = [System.Diagnostics.Stopwatch]::StartNew()
    while ($timer.ElapsedMilliseconds -lt 8000) {
        try {
            $reply = $serial.ReadLine().Trim()
        } catch [System.TimeoutException] {
            continue
        }
        if ($reply -eq $Expected) { return }
        if ($reply.StartsWith('ERR ')) { throw "Waiting for '$Expected': $reply" }
    }
    throw "Timed out waiting for '$Expected'. Check that the updated AppLoader is running."
}

$started = $false
try {
    $serial.Open()
    Start-Sleep -Milliseconds 750
    $serial.DiscardInBuffer()

    $begin = "$startCommand $($bytes.Length)"
    if ($Replace) { $begin += ' replace' }
    Send-SetupFrame $begin 'OK uploadsetup ready'
    $started = $true
    for ($position = 0; $position -lt $digest.Length; $position += 32) {
        $hashChunk = $digest.Substring($position, 32)
        Send-SetupFrame "uploadsetup-hash $hashChunk" 'OK uploadsetup hash'
    }


    # Hex encoding doubles the payload length. Keep USB command lines short.
    $chunkSize = 16
    for ($offset = 0; $offset -lt $bytes.Length; $offset += $chunkSize) {
        $count = [Math]::Min($chunkSize, $bytes.Length - $offset)
        $hex = [System.BitConverter]::ToString($bytes, $offset, $count).Replace('-', '')
        Send-SetupFrame "uploadsetup-data $hex" 'OK uploadsetup data'
    }
    Send-SetupFrame 'uploadsetup-end' "OK uploadsetup saved $target"
    $started = $false
    Write-Output "Saved $($bytes.Length) bytes to $target on $Port."
} finally {
    if ($started -and $serial.IsOpen) {
        try { $serial.WriteLine('uploadsetup-abort') } catch { }
    }
    $serial.Dispose()
}

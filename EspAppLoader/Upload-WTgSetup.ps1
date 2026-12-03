param(
    [string]$Port = 'COM3'
)

$ErrorActionPreference = 'Stop'
$sender = Join-Path $PSScriptRoot 'Send-WTgSetup.ps1'
$config = Join-Path $PSScriptRoot 'setup.cfg'

foreach ($file in @($sender, $config)) {
    if (-not (Test-Path -LiteralPath $file -PathType Leaf)) {
        throw "Missing file: $file"
    }
}

Unblock-File -LiteralPath $sender
& $sender -Port $Port -Path $config -Replace

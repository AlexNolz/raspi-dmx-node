param(
    [string]$RaspiAddress = "192.168.137.232",
    [int]$ListenPort = 2222
)

$ErrorActionPreference = "Stop"

if ([string]::IsNullOrWhiteSpace($RaspiAddress)) {
    throw "RaspiAddress is empty. Pass the Raspberry Pi IPv4 address, for example: -RaspiAddress 192.168.137.232"
}

if ($RaspiAddress -notmatch '^\d{1,3}(\.\d{1,3}){3}$') {
    throw "RaspiAddress must be an IPv4 address, got: '$RaspiAddress'"
}

netsh interface portproxy delete v4tov4 listenaddress=0.0.0.0 listenport=$ListenPort 2>$null | Out-Null
netsh interface portproxy add v4tov4 listenaddress=0.0.0.0 listenport=$ListenPort connectaddress=$RaspiAddress connectport=22

$ruleName = "WSL to raspi-dmx SSH $ListenPort"
$existingRule = Get-NetFirewallRule -DisplayName $ruleName -ErrorAction SilentlyContinue
if ($null -eq $existingRule) {
    New-NetFirewallRule `
        -DisplayName $ruleName `
        -Direction Inbound `
        -Action Allow `
        -Protocol TCP `
        -LocalPort $ListenPort | Out-Null
}

Write-Host "Portproxy active: WSL/Windows :$ListenPort -> $RaspiAddress:22"
Write-Host "From WSL use:"
Write-Host "  make deploy RASPI_HOST=172.31.64.1 RASPI_PORT=$ListenPort"
Write-Host "  make run-remote RASPI_HOST=172.31.64.1 RASPI_PORT=$ListenPort"

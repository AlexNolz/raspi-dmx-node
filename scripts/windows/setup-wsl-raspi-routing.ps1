param(
    [string]$RaspiName = "raspi-dmx",
    [string]$RaspiAddress = "",
    [string]$IcsAddress = "192.168.137.1"
)

$ErrorActionPreference = "Stop"

if ([string]::IsNullOrWhiteSpace($RaspiAddress)) {
    $resolved = Resolve-DnsName $RaspiName -ErrorAction SilentlyContinue |
        Where-Object { $_.IPAddress -match '^\d{1,3}(\.\d{1,3}){3}$' } |
        Select-Object -First 1 -ExpandProperty IPAddress

    if (-not [string]::IsNullOrWhiteSpace($resolved)) {
        $RaspiAddress = $resolved
    }
}

if ([string]::IsNullOrWhiteSpace($RaspiAddress)) {
    throw "Could not resolve $RaspiName. Pass -RaspiAddress explicitly, for example: -RaspiAddress 192.168.137.232"
}

if ($RaspiAddress -notmatch '^\d{1,3}(\.\d{1,3}){3}$') {
    throw "RaspiAddress must be an IPv4 address, got: '$RaspiAddress'"
}

$wslIp = Get-NetIPAddress -AddressFamily IPv4 |
    Where-Object { $_.InterfaceAlias -like "vEthernet (WSL*" } |
    Select-Object -First 1

if ($null -eq $wslIp) {
    throw "Could not find the WSL virtual Ethernet interface. Is WSL running?"
}

$icsIp = Get-NetIPAddress -AddressFamily IPv4 |
    Where-Object { $_.IPAddress -eq $IcsAddress } |
    Select-Object -First 1

if ($null -eq $icsIp) {
    throw "Could not find the Windows ICS interface with address $IcsAddress."
}

Set-ItemProperty `
    -Path "HKLM:\SYSTEM\CurrentControlSet\Services\Tcpip\Parameters" `
    -Name "IPEnableRouter" `
    -Value 1

Set-NetIPInterface -InterfaceAlias $wslIp.InterfaceAlias -AddressFamily IPv4 -Forwarding Enabled
Set-NetIPInterface -InterfaceAlias $icsIp.InterfaceAlias -AddressFamily IPv4 -Forwarding Enabled

Write-Host "Windows IPv4 forwarding enabled:"
Write-Host "  WSL interface: $($wslIp.InterfaceAlias) $($wslIp.IPAddress)/$($wslIp.PrefixLength)"
Write-Host "  ICS interface: $($icsIp.InterfaceAlias) $($icsIp.IPAddress)"
Write-Host "  Raspberry Pi:  $RaspiName -> $RaspiAddress"
Write-Host ""
Write-Host "Now run in WSL:"
Write-Host "  make setup-wsl-route"
Write-Host "  ssh root@raspi-dmx"
Write-Host "  make deploy"
Write-Host "  make run-remote"

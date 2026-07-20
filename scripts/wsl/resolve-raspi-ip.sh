#!/bin/sh
set -eu

RASPI_NAME="${1:-raspi-dmx}"

if command -v powershell.exe >/dev/null 2>&1; then
    powershell.exe -NoProfile -Command "\$ErrorActionPreference = 'SilentlyContinue'; Resolve-DnsName '$RASPI_NAME' | Where-Object { \$_.IPAddress -match '^\d+\.\d+\.\d+\.\d+$' } | Select-Object -First 1 -ExpandProperty IPAddress" 2>/dev/null |
        tr -d '\r' |
        awk 'NF { print; exit }'
    exit 0
fi

getent hosts "$RASPI_NAME" "$RASPI_NAME.mshome.net" 2>/dev/null |
    awk '$1 ~ /^[0-9]+\.[0-9]+\.[0-9]+\.[0-9]+$/ { print $1; exit }'

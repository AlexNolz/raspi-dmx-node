#!/bin/sh
set -eu

RASPI_NAME="${RASPI_NAME:-raspi-dmx}"
SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
RASPI_IP="${1:-${RASPI_IP:-}}"
RASPI_NET="${RASPI_NET:-192.168.137.0/24}"
WSL_GATEWAY="${WSL_GATEWAY:-$(ip route 2>/dev/null | sed -n 's/default via \([^ ]*\).*/\1/p' | head -n1)}"
WRITE_HOSTS="${WRITE_HOSTS:-0}"

if [ -z "$RASPI_IP" ]; then
    RASPI_IP="$("$SCRIPT_DIR/resolve-raspi-ip.sh" "$RASPI_NAME" || true)"
fi

if [ -z "$RASPI_IP" ]; then
    echo "Could not resolve $RASPI_NAME from WSL or Windows. Pass RASPI_IP explicitly." >&2
    echo "Usage: make setup-wsl-route RASPI_IP=192.168.137.232" >&2
    exit 2
fi

if [ -z "$WSL_GATEWAY" ]; then
    echo "Could not detect the WSL gateway. Pass WSL_GATEWAY explicitly." >&2
    exit 2
fi

sudo ip route replace "$RASPI_NET" via "$WSL_GATEWAY"

if [ "$WRITE_HOSTS" = "1" ]; then
    hosts_tmp="$(mktemp)"
    awk '
    {
        for (i = 2; i <= NF; i++) {
            if ($i == "raspi-dmx" || $i == "raspi-dmx.mshome.net") {
                next
            }
        }
        print
    }
    ' /etc/hosts > "$hosts_tmp"

    printf "%s raspi-dmx raspi-dmx.mshome.net\n" "$RASPI_IP" >> "$hosts_tmp"

    sudo cp /etc/hosts /etc/hosts.bak.raspi-dmx
    sudo install -m 644 "$hosts_tmp" /etc/hosts
    rm -f "$hosts_tmp"
    echo "WSL hosts entry active: raspi-dmx -> $RASPI_IP"
fi

echo "WSL route active: $RASPI_NET via $WSL_GATEWAY"
echo "Raspberry Pi resolved: $RASPI_NAME -> $RASPI_IP"
getent hosts raspi-dmx || true
ip route get "$RASPI_IP" || true

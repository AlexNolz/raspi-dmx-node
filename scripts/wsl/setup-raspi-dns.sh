#!/bin/sh
set -eu

ICS_DNS="${ICS_DNS:-192.168.137.1}"
SEARCH_DOMAIN="${SEARCH_DOMAIN:-mshome.net}"

if [ "$(id -u)" -eq 0 ]; then
    echo "Run this as your normal WSL user. The script uses sudo for system files." >&2
    exit 2
fi

if ! command -v sudo >/dev/null 2>&1; then
    echo "sudo is required." >&2
    exit 2
fi

fallback_nameservers="$(
    awk '/^nameserver[[:space:]]+/ {print $2}' /etc/resolv.conf 2>/dev/null |
    awk -v ics="$ICS_DNS" '$1 != ics'
)"

sudo cp /etc/resolv.conf /etc/resolv.conf.bak.raspi-dmx

if [ -f /etc/wsl.conf ]; then
    sudo cp /etc/wsl.conf /etc/wsl.conf.bak.raspi-dmx
else
    printf '' | sudo tee /etc/wsl.conf >/dev/null
fi

if ! grep -q '^\[network\]' /etc/wsl.conf; then
    {
        printf '\n'
        printf '[network]\n'
        printf 'generateResolvConf = false\n'
    } | sudo tee -a /etc/wsl.conf >/dev/null
elif ! awk '
    /^\[network\]/ { in_network = 1; next }
    /^\[/ { in_network = 0 }
    in_network && /^[[:space:]]*generateResolvConf[[:space:]]*=[[:space:]]*false[[:space:]]*$/ { found = 1 }
    END { exit found ? 0 : 1 }
' /etc/wsl.conf; then
    echo "WARNING: /etc/wsl.conf already has [network], but not generateResolvConf = false." >&2
    echo "Add this manually under [network] if WSL overwrites /etc/resolv.conf after restart:" >&2
    echo "  generateResolvConf = false" >&2
fi

resolv_tmp="$(mktemp)"
{
    printf '# Managed by raspi-dmx-node setup. Backup: /etc/resolv.conf.bak.raspi-dmx\n'
    printf 'search %s\n' "$SEARCH_DOMAIN"
    printf 'nameserver %s\n' "$ICS_DNS"
    for ns in $fallback_nameservers; do
        printf 'nameserver %s\n' "$ns"
    done
    printf 'options timeout:2 attempts:2\n'
} > "$resolv_tmp"

sudo install -m 644 "$resolv_tmp" /etc/resolv.conf
rm -f "$resolv_tmp"

echo "WSL DNS configured:"
echo "  search domain: $SEARCH_DOMAIN"
echo "  first DNS:     $ICS_DNS"
if [ -n "$fallback_nameservers" ]; then
    echo "  fallback DNS:  $fallback_nameservers"
fi
echo ""
echo "Now test:"
echo "  getent hosts raspi-dmx"
echo "  getent hosts raspi-dmx.$SEARCH_DOMAIN"

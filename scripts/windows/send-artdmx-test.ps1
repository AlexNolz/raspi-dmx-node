param(
    [Parameter(Mandatory = $true)]
    [string]$Target,

    [int]$Universe = 0,
    [int]$Channel = 1,
    [int]$Value = 255,

    [string[]]$Set = @()
)

if ($Universe -lt 0 -or $Universe -gt 32767) {
    throw "Universe must be in range 0..32767."
}

function Set-DmxValue {
    param(
        [byte[]]$Packet,
        [int]$DmxChannel,
        [int]$DmxValue
    )

    if ($DmxChannel -lt 1 -or $DmxChannel -gt 512) {
        throw "Channel must be in range 1..512."
    }

    if ($DmxValue -lt 0 -or $DmxValue -gt 255) {
        throw "Value must be in range 0..255."
    }

    $Packet[18 + ($DmxChannel - 1)] = [byte]$DmxValue
}

$packet = New-Object byte[] (18 + 512)
$id = [Text.Encoding]::ASCII.GetBytes("Art-Net")
[Array]::Copy($id, 0, $packet, 0, $id.Length)
$packet[7] = 0

# OpArtDmx 0x5000, little endian.
$packet[8] = 0x00
$packet[9] = 0x50

# Art-Net protocol version 14.
$packet[10] = 0x00
$packet[11] = 0x0e

$packet[12] = 1 # Sequence.
$packet[13] = 0 # Physical.

# Universe is little endian.
$packet[14] = $Universe -band 0xff
$packet[15] = ($Universe -shr 8) -band 0xff

# DMX length is big endian.
$packet[16] = 0x02
$packet[17] = 0x00

if ($Set.Count -eq 0) {
    Set-DmxValue -Packet $packet -DmxChannel $Channel -DmxValue $Value
    $description = "channel=$Channel value=$Value"
}
else {
    $parts = @()
    foreach ($entry in $Set) {
        if ($entry -notmatch '^(\d+)=(\d+)$') {
            throw "Invalid -Set entry '$entry'. Use CHANNEL=VALUE, for example -Set 1=255,2=120."
        }

        $setChannel = [int]$Matches[1]
        $setValue = [int]$Matches[2]
        Set-DmxValue -Packet $packet -DmxChannel $setChannel -DmxValue $setValue
        $parts += "ch$setChannel=$setValue"
    }
    $description = ($parts -join " ")
}

$udp = [System.Net.Sockets.UdpClient]::new()
try {
    [void]$udp.Send($packet, $packet.Length, $Target, 6454)
    Write-Host "Sent ArtDMX to $Target`:6454 universe=$Universe $description"
}
finally {
    $udp.Close()
}

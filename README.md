# raspi-dmx-node

Art-Net-zu-DMX-Node fuer einen Raspberry Pi mit Waveshare RS485 CAN HAT.

Der Node empfaengt ArtDMX von QLC+ auf UDP Port 6454, antwortet auf ArtPoll und
gibt Universe 0 als echtes DMX512 ueber den UART/RS485-Ausgang aus. Fuer Tests
kann der RS485-Ausgang abgeschaltet werden, dann wird nur geloggt.

## Hardware

Getestete Ziel-Hardware:

```text
Raspberry Pi 1 B+
Alpine Linux armhf
Waveshare RS485 CAN HAT
```

Das Waveshare-Shield nutzt fuer RS485 den Raspberry-Pi-UART. Ab Werk schaltet
das Board TX/RX automatisch. Deshalb braucht der Node normalerweise keinen
GPIO fuer die RS485-Richtung.

Optional kann `--rse-gpio 4` verwendet werden, wenn das Shield hardwareseitig
auf manuelle RSE-Steuerung umgebaut ist. Ohne diesen Umbau nicht aktivieren.

Wichtig: Der UART darf nicht gleichzeitig als Login-Konsole benutzt werden.
Wenn auf den GPIO-UART noch eine serielle Alpine-Konsole laeuft, stoert das DMX.
Fuer DMX also per SSH arbeiten und die serielle Konsole auf dem UART abschalten.

## DMX-Ausgabe

Default:

```text
UART:       /dev/serial0
Baudrate:   250000
Format:     8N2
Break:      120 us
MAB:        16 us
Refresh:    40 fps
Startcode:  0
Kanaele:    512
```

Falls `/dev/serial0` auf Alpine nicht existiert, pruefen:

```sh
ls -l /dev/serial* /dev/ttyAMA* /dev/ttyS* 2>/dev/null
```

Auf einem Raspberry Pi 1 ist der UART oft direkt:

```text
/dev/ttyAMA0
```

Dann so starten:

```sh
./raspi-dmx-node --dmx-device /dev/ttyAMA0
```

## Build

Auf Alpine Linux direkt auf dem Pi:

```sh
apk add git build-base
make
```

Cross-Compile auf dem Entwicklungsrechner fuer Raspberry Pi 1 / ARM1176 /
Alpine armhf:

```sh
git submodule update --init --recursive
make toolchain-pi1
make pi1
```

Das erzeugt:

```text
build/pi1/raspi-dmx-node
```

Das Binary ist statisch gelinkt und braucht auf Alpine keine extra
`libstdc++`.

## Start auf dem Raspi

Kopieren, zum Beispiel aus Windows PowerShell:

```powershell
scp "\\wsl.localhost\Ubuntu-24.04\home\alexn\raspi_projekte\raspi-dmx-node\build\pi1\raspi-dmx-node" root@raspi-dmx:/root/raspi-dmx-node
```

Starten:

```sh
cd /root
chmod +x raspi-dmx-node
./raspi-dmx-node
```

Nur Art-Net empfangen und loggen, ohne RS485/DMX:

```sh
./raspi-dmx-node --no-dmx
```

Art-Net-Diagnose, wenn unklar ist, welches Universe QLC+ wirklich sendet:

```sh
./raspi-dmx-node --no-dmx --debug-artdmx --log-all-dmx
```

Dann sieht man jedes ArtDMX-Paket:

```text
ArtDMX packet from 10.0.0.63:6454 universe=0 expected=0 declared=512 available=512 used=512 accepted
```

Wenn dort `ignored` steht, passt das Universe nicht. Entweder QLC+ auf dieses
Art-Net-Universe stellen oder den Node passend starten:

```sh
./raspi-dmx-node --universe 1
```

Zum schnellen Testen kann der Node jedes Universe akzeptieren:

```sh
./raspi-dmx-node --no-dmx --any-universe --debug-artdmx --log-all-dmx
```

QLC+ als Fehlerquelle ausschliessen, aus Windows PowerShell:

```powershell
.\scripts\windows\send-artdmx-test.ps1 -Target 10.0.0.2 -Universe 0 -Channel 1 -Value 255
.\scripts\windows\send-artdmx-test.ps1 -Target 10.0.0.2 -Universe 1 -Channel 1 -Value 127
```

Am Raspi muss dann sichtbar sein, ob Universe 0 oder 1 angenommen oder
ignoriert wird.

Mit explizitem UART:

```sh
./raspi-dmx-node --dmx-device /dev/ttyAMA0
```

Mit manuellem RSE-GPIO, nur falls das Shield dafuer umgebaut ist:

```sh
./raspi-dmx-node --dmx-device /dev/ttyAMA0 --rse-gpio 4
```

## QLC+

Aktueller getesteter Aufbau:

```text
QLC+ Interface:      10.0.0.63
Raspi Art-Net Node:  10.0.0.2
QLC+ Universe:       1
Art-Net Universe:    0
```

In QLC+:

```text
Inputs/Outputs -> Universe 1 -> Output ArtNet aktivieren
ArtNet Plugin -> IP Address 10.0.0.2 oder Broadcast 10.0.0.255
ArtNet Universe 0
```

QLC+ sendet echte DMX-Werte erst sinnvoll, wenn Fixtures/Lampen im Universe
gepatcht sind.

## Make Targets

```sh
make                 # baut ./raspi-dmx-node lokal
make pi1             # baut build/pi1/raspi-dmx-node per musl-Cross-Compiler
make deploy          # kopiert das Pi-1-Binary per scp auf den Raspi
make run-remote      # startet das Binary per ssh auf dem Raspi
make compile-commands # aktualisiert IntelliSense-Daten
make clean           # entfernt Build-Artefakte
```

Die Remote-Ziele verwenden standardmaessig:

```text
RASPI_USER=root
RASPI_HOST=raspi-dmx
RASPI_PATH=/root/raspi-dmx-node
```

Diese Werte koennen beim Aufruf ueberschrieben werden:

```sh
make deploy RASPI_HOST=10.0.0.2
```

## Alpine diskless/apkovl

Konfigurationsaenderungen auf dem Raspberry Pi werden erst mit folgendem Befehl
persistiert:

```sh
lbu commit -d
```

## Projektstruktur

```text
inc/raspi_dmx/
  ArtNetNode.hpp       Art-Net UDP Node und Poll Reply
  Config.hpp           CLI-Konfiguration
  Constants.hpp        Protokoll-Konstanten
  DmxFrame.hpp         DMX-Kanalpuffer und Change Tracking
  DmxOutput.hpp        Output-Interface
  GpioLine.hpp         optionaler sysfs-GPIO-Treiber fuer RSE
  SerialDmxOutput.hpp  UART/RS485 DMX512-Treiber

src/
  ArtNetNode.cpp
  Config.cpp
  DmxFrame.cpp
  GpioLine.cpp
  SerialDmxOutput.cpp
  main.cpp
```

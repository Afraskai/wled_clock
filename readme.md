# Adaptive Analog Clock für WLED

Eigenständiger WLED-Usermod für analoge LED-Uhren mit **12 oder mehr LEDs**. Die Firmwarebasis bleibt unverändert; dieses Projekt wird nur beim Build als Usermod eingebunden. Fixiert und getestet wird gegen **WLED 16.0.1** (`v16.0.1`, Commit `29b389d`).

## Was der Usermod verbessert

- Alle LED-Indizes sind nullbasiert. Für die vorhandene 40-LED-Uhr lauten die korrekten Werte **First LED 0**, **Last LED 39**, **12h LED 20**.
- Der Sekundenzeiger nutzt im Standardmodus **Smooth** Millisekunden und einen weichen Übergang zwischen zwei Nachbar-LEDs. Bei 40 LEDs entspricht eine Position genau 1,5 Sekunden; ein Umlauf dauert weiterhin genau 60 Sekunden.
- Minuten- und Stundenzeiger werden aus der fortlaufenden Zeit berechnet und wechseln dadurch in gleichmäßigen Intervallen.
- Die zwölf Stundenmarken werden auf die nächstgelegenen LEDs verteilt.
- Überlappende Zeiger werden standardmäßig additiv gemischt, zum Beispiel Rot + Grün = Gelb. Dadurch überschreibt kein Zeiger einen anderen. Ohne **Blend Colors** gilt die Priorität Stunde > Minute > Sekunde > Stundenmarke.
- Ungültige Ringbereiche, weniger als zwölf LEDs, ungültige Modi oder fehlerhafte RGB-Werte führen zu keinem Pixelzugriff außerhalb des Stripes. Der Status erscheint in der WLED-Info.

**Physikalische Grenze:** Weniger als 60 LEDs können keine 60 eindeutigen Sekundenpositionen darstellen. Der klassische Modus **Tick** muss bei 40 LEDs daher sichtbar mal nach einer und mal nach zwei Sekunden springen. Für genau eine LED pro Sekunde werden 60 LEDs benötigt. Vielfache von zwölf LEDs haben besonders symmetrische Stundenmarken.

## Projektstruktur

- `src/adaptive_analog_clock.cpp`: WLED-Anbindung, Rendering und Einstellungen
- `src/clock_math.h`: davon getrennte, reine Rechenlogik
- `tests/test_clock_math.cpp`: native C++-Tests
- `WLED/`: unverändertes WLED-Submodule auf Tag `v16.0.1`

## Native Tests

Voraussetzung ist ein C++11-fähiger Compiler:

```sh
mkdir -p build
g++ -std=c++11 -Wall -Wextra -Werror -pedantic tests/test_clock_math.cpp -o build/test_clock_math
./build/test_clock_math
```

## Firmware bauen

Benötigt werden Git und [uv](https://docs.astral.sh/uv/). Die folgenden Fish-Befehle installieren die von WLED geforderte Node-20-Version ausschließlich lokal unter `build/`; eine vorhandene Node-Installation kann stattdessen verwendet werden.

```fish
git submodule update --init
uvx --from nodeenv nodeenv --node=20.18.3 build/node
set -x PATH "$PWD/build/node/bin" $PATH
cp platformio_override.ini.example WLED/platformio_override.ini
cd WLED
npm ci
npm run build
cd ..
uvx --with pip --from platformio==6.1.17 pio run -d WLED -e esp32dev_adaptive_clock
```

Die Build-Umgebung erbt `esp32dev` einschließlich **AudioReactive**. Das fertige Image liegt unter:

```text
WLED/.pio/build/esp32dev_adaptive_clock/firmware.bin
```

Die Beispielkonfiguration verwendet `wled-adaptive-analog-clock = symlink://..`. Sie funktioniert daher nur mit der dokumentierten Struktur, bei der `WLED/` direkt im Usermod-Projekt liegt und PlatformIO mit `-d WLED` aufgerufen wird.

## Konfiguration der 40-LED-Uhr nach einem ausdrücklich freigegebenen Update

1. Vor einem OTA-Update WLED-Konfiguration und Presets sichern. Das Update wird **nicht** automatisch von diesem Projekt durchgeführt.
2. Unter **Config → Time & Macros → Clock** das bisherige **Analog Clock overlay** auf **None** stellen. Der neue Usermod bleibt absichtlich inaktiv, solange das alte Overlay läuft.
3. Unter **Config → Usermods → Adaptive Analog Clock** einstellen:

   | Einstellung | Wert |
   |---|---:|
   | Overlay Enabled | aktiv |
   | First LED | 0 |
   | Last LED | 39 |
   | 12h LED | 20 |
   | Hour Marks Enabled | nach Wunsch |
   | Show Seconds | aktiv |
   | Seconds Mode | 1 (Smooth) |
   | Blend Colors | aktiv |

4. Für beste Lesbarkeit den Effekt **Solid** mit schwarzer Hintergrundfarbe verwenden.
5. Einstellungen speichern und einen vollständigen Minutenumlauf prüfen.

Für andere Ringe sind First/Last/12h an die reale Verdrahtung anzupassen. Unterstützt werden 12 LEDs bis zur tatsächlich konfigurierten WLED-Strip-Länge.

## Betrieb und Updates

Der Usermod verändert weder NTP- noch Netzwerk-, MQTT-, Preset- oder LED-Einstellungen. Das alte Overlay wird nicht heimlich deaktiviert. Bei WLED-Upgrades sollte die fixierte Submodule-Version bewusst aktualisiert und anschließend erneut getestet sowie kompiliert werden.

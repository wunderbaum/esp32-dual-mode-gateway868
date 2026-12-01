# RF868 Dual Gateway

[English](README.md) | [Deutsch](README.de.md)

ESP32-C3-Gateway für LaCrosse-Temperatur-/Luftfeuchtesensoren und ELV-EC3000-Energiezähler mit einem RFM69-Funkmodul. Das Gateway bietet ein lokales Web-Dashboard, MQTT-/Home-Assistant-Erkennung, konfigurierbare Empfangszeitfenster, Sensorfilter und eine Firmware-Installation direkt im Browser.

> **Getestete Plattform:** ESP32-C3 Super Mini. Die weiteren PlatformIO-Umgebungen sind enthalten, wurden mit diesem Projekt aber noch nicht verifiziert.

## Installation im Browser

Öffne den **[RF868 Web Flasher](https://wunderbaum.github.io/esp32-dual-mode-gateway868/)** in Chrome oder Microsoft Edge. Verbinde den ESP32-C3 mit einem USB-Datenkabel und klicke auf **Install**. Im Browser wählst du anschließend den seriellen Anschluss des Geräts aus.

Der Flasher installiert Bootloader, Partitionstabelle und Firmware. Bei einer Neuinstallation können gespeicherte Einstellungen gelöscht werden; der Flasher fragt vor dem Löschen nach. Die Installation benötigt HTTPS und Web-Serial-Unterstützung. Firefox und iOS-Browser werden nicht unterstützt.

## Ersteinrichtung

1. Verbinde das RFM69-Modul mit dem ESP32-C3:

   | RFM69 | ESP32-C3 Super Mini |
   | --- | --- |
   | SCK | GPIO 4 |
   | MISO | GPIO 5 |
   | MOSI | GPIO 6 |
   | NSS / CS | GPIO 7 |
   | RESET | GPIO 2 |
   | DIO0 | GPIO 3 |
   | VCC / GND | Passende Versorgung des Moduls / GND |

   Prüfe vor dem Anschließen die Spannungsanforderungen des RFM69-Moduls und verwende eine geeignete Antenne.

2. Wenn noch kein WLAN gespeichert ist, startet das Gateway einen eigenen WLAN-Zugangspunkt:
   - SSID: `RF868-Gateway`
   - Passwort: `rf868setup`
   - Dashboard: [http://192.168.4.1](http://192.168.4.1)
3. Trage im Dashboard WLAN- und optional MQTT-Einstellungen ein. Nach dem Speichern startet das Gateway neu.
4. Ändere das voreingestellte OTA-Passwort `admin`, bevor du das Dashboard in einem nicht vertrauenswürdigen Netzwerk erreichbar machst.

## Ein Funkmodul für beide Protokolle

**Es wird nur ein RFM69-Modul benötigt.** Das Gateway konfiguriert dasselbe Funkmodul automatisch um und wechselt zwischen den Empfangsprofilen von LaCrosse und EC3000. Ein zweites Funkmodul ist nicht erforderlich.

Die voreingestellten Empfangszeitfenster betragen 15 Sekunden für LaCrosse und 75 Sekunden für EC3000. Sobald die erwarteten LaCrosse-Sensoren gemeldet haben, kann das Gateway vorzeitig zu EC3000 wechseln. Andernfalls wechselt es nach Ablauf des Zeitfensters. Nach dem EC3000-Zeitfenster kehrt es zum LaCrosse-Empfang zurück.

Das Funkmodul kann jeweils nur ein Protokoll gleichzeitig empfangen. Deshalb kann ein Funkpaket verpasst werden, während das Modul auf das andere Empfangsprofil eingestellt ist. Normalerweise ist das unkritisch, weil die Sensoren regelmäßig neue Messwerte senden: Ein späterer Messwert aktualisiert Dashboard und MQTT-Status. Im ungünstigsten Fall verzögert sich die Aktualisierung bis zum nächsten Empfangsfenster. Meldet ein Sensor nur selten, kannst du das Empfangszeitfenster dieses Protokolls im Dashboard verlängern.

## MQTT-Veröffentlichung

Neu erkannte Sensoren und EC3000-Zähler sind zunächst deaktiviert, damit nicht versehentlich Geräte aus der Nachbarschaft veröffentlicht werden. Schalte im Dashboard jeden gewünschten Eintrag auf **An**. Aktivierte Geräte werden per MQTT Discovery eingebunden und veröffentlichen ihre Messwerte als JSON auf einem retained Topic mit der Endung `/state`. Bei einer MQTT-Neuverbindung oder beim Aktivieren eines Geräts sendet das Gateway den zuletzt empfangenen Messwert erneut.

Das Standard-Basis-Topic lautet `rf868-gateway`. Ein EC3000 veröffentlicht beispielsweise auf `rf868-gateway/ec3000/<hex-id>/state`; der Payload enthält Aliasname, Leistung, Energie, Spannung, Strom und RSSI. LaCrosse-Topics verwenden die dauerhafte logische ID, die sich beim Batteriewechsel nicht ändert; der Payload enthält zusätzlich die aktuelle Funk-ID und den konfigurierten Aliasnamen.

## Dashboard-Screenshots

### LaCrosse-Sensoren

![LaCrosse-Sensorkarten mit Temperatur, Luftfeuchte, RSSI, Batteriesteuerung und Messverlauf](docs/images/lacrosse-sensors.png)

### EC3000-Energiezähler

![EC3000-Zählerkarten mit Leistung, Energie, Relativwert, Aliasnamen und Messverlauf](docs/images/ec3000-meters.png)

## Aus dem Quellcode bauen

Installiere [PlatformIO Core](https://platformio.org/install/cli) und führe anschließend folgenden Befehl aus:

```sh
pio run
```

Die Standardumgebung baut die Firmware für den ESP32-C3 Super Mini. Das OTA-Firmware-Image liegt danach hier:

```text
.pio/build/esp32-c3-super-mini/firmware.bin
```

Zum Flashen über USB verbindest du das Board und führst diesen Befehl aus:

```sh
pio run -t upload
```

Ein Release-Tag im Format `vX.Y.Z` baut die C3-Firmware, veröffentlicht das OTA-Image in GitHub Releases und aktualisiert den Web Flasher auf GitHub Pages.

## Funktionen

- Empfang von LaCrosse-Temperatur-/Luftfeuchtemesswerten und EC3000-Leistungs-/Energiewerten
- Empfangszeitfenster und Sensor-Whitelist/-Blacklist pro Protokoll
- Web-Dashboard mit relativer Anzeige des letzten Empfangs und Messwertverläufen
- Die letzten 24 Messwerte pro Gerät bleiben im RAM; nach einem Neustart beginnt die Historie neu
- MQTT-Veröffentlichung und Home-Assistant-Erkennung
- OTA-Update im Browser und USB-Web-Flasher
- Erkennung und Statusanzeige des RFM69-Moduls

Der Funkbetrieb erfolgt im 868-MHz-Band. Stelle sicher, dass Hardware und Nutzung den örtlichen Funkvorschriften entsprechen.

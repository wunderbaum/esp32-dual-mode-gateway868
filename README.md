# RF868 Dual Gateway

[English](README.md) | [Deutsch](README.de.md)

ESP32-C3 gateway for LaCrosse temperature/humidity sensors and ELV EC3000 energy meters using an RFM69 radio module. It provides a local web dashboard, MQTT/Home Assistant discovery, configurable receive windows, sensor filtering, and browser-based firmware installation.

> **Tested target:** ESP32-C3 Super Mini. Other PlatformIO environments are included but have not been verified with this project.

## Install in a browser

Open the **[RF868 Web Flasher](https://wunderbaum.github.io/esp32-dual-mode-gateway868/)** in Chrome or Microsoft Edge, connect the ESP32-C3 with a USB data cable, and select **Install**. The browser will ask you to select the device's serial port.

The flasher installs the bootloader, partition table, and application. A clean installation may erase settings stored on the device; the flasher asks before erasing. The browser installer requires HTTPS and Web Serial support. Firefox and iOS browsers are not supported.

## First setup

1. Connect the RFM69 module to the ESP32-C3:

   | RFM69 | ESP32-C3 Super Mini |
   | --- | --- |
   | SCK | GPIO 4 |
   | MISO | GPIO 5 |
   | MOSI | GPIO 6 |
   | NSS / CS | GPIO 7 |
   | RESET | GPIO 2 |
   | DIO0 | GPIO 3 |
   | VCC / GND | Appropriate module supply / GND |

   Check the RFM69 module's voltage requirements before wiring it. Use a suitable antenna.

2. With no saved Wi-Fi network, the gateway creates the setup access point:
   - SSID: `RF868-Gateway`
   - Password: `rf868setup`
   - Dashboard: [http://192.168.4.1](http://192.168.4.1)
3. Enter Wi-Fi and optional MQTT settings in the dashboard. The gateway restarts after saving.
4. Change the OTA password from its default, `admin`, before exposing the dashboard to an untrusted network.

## One radio for both protocols

**Only one RFM69 module is required.** The gateway automatically reconfigures that same radio and alternates between the LaCrosse and EC3000 receive profiles; a second radio module is not needed.

The default receive windows are 15 seconds for LaCrosse and 75 seconds for EC3000. When the expected LaCrosse sensors have reported, the gateway can switch to EC3000 early; otherwise it changes modes when the window expires. It then returns to LaCrosse after the EC3000 window.

The radio listens to only one protocol at a time, so a packet can be missed while it is tuned to the other profile. This is generally not critical because the sensors send periodic readings: a later reading updates the dashboard and MQTT state. At worst, an update may be delayed until the next listening window. If a sensor reports infrequently, adjust the receive airtime in the dashboard to give that protocol a longer window.

## MQTT publishing

Newly discovered sensors and EC3000 meters are disabled by default so nearby devices are not published accidentally. In the dashboard, switch each device you want to publish to **On**. Enabled devices are exposed through MQTT Discovery and publish their measurements as JSON on a retained topic ending in `/state`. The gateway republishes the last received values when MQTT reconnects or when a device is enabled.

The default base topic is `rf868-gateway`. For example, an EC3000 publishes to `rf868-gateway/ec3000/<hex-id>/state`; its payload contains the configured alias, power, energy, voltage, current, and RSSI. LaCrosse topics use the persistent logical ID, which remains the same after a battery replacement; their payload includes both the current RF ID and configured alias.

## Dashboard screenshots

### LaCrosse sensors

![LaCrosse sensor cards showing temperature, humidity, RSSI, battery controls, and measurement history](docs/images/lacrosse-sensors.png)

### EC3000 energy meters

![EC3000 meter cards showing power, energy, relative level, alias names, and measurement history](docs/images/ec3000-meters.png)

## Build from source

Install [PlatformIO Core](https://platformio.org/install/cli), then run:

```sh
pio run
```

The default environment builds the ESP32-C3 Super Mini. The OTA application image is written to:

```text
.pio/build/esp32-c3-super-mini/firmware.bin
```

To flash over USB with PlatformIO, connect the board and run:

```sh
pio run -t upload
```

Tagging a release as `vX.Y.Z` builds the C3 firmware, publishes the OTA image to GitHub Releases, and updates the web flasher on GitHub Pages.

## Features

- LaCrosse temperature/humidity and EC3000 power/energy reception
- Per-mode receive airtime and sensor allowlist/blocklist
- Web dashboard with relative last-heard time and recent measurement charts
- Up to 24 readings per device retained in RAM; history clears after a reboot
- MQTT publishing and Home Assistant discovery
- Browser OTA upload and USB web flasher
- RFM69 module presence/status reporting

The radio uses the 868 MHz band. Make sure your hardware and use comply with local radio regulations.

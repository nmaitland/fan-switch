# fan-switch

ESP32 fan speed controller firmware for M5StickC.

Controls a multi-speed ceiling/pedestal fan via an I2C relay board. Supports three control methods: a physical button, a REST API over WiFi, and the RemoteXY mobile app. A WS2812 LED provides colour-coded speed feedback (green, yellow, orange, red).

## Hardware

- M5StickC (ESP32) or similar ESP32 dev board
- Multi-channel I2C relay board like [this Grove one](https://wiki.seeedstudio.com/Grove-4-Channel_SPDT_Relay/ (address 0x11))
- WS2812 NeoPixel LED (GPIO 27)
- Momentary push button (GPIO 39)

## API

- `GET /api/v1/fan/` — current speed
- `GET /api/v1/fan/+` — increase speed
- `GET /api/v1/fan/-` — decrease speed
- `GET /api/v1/system/info` — chip info

The device advertises itself via mDNS as `fan_server`.

## Build

Requires [PlatformIO](https://platformio.org/).

```bash
pio run -t upload
```

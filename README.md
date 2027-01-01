# MiniSmartSense

*Status: v1 — under development.*

| Front view | Back view |
| :---: | :---: |
| ![MiniSmartSense Front View](docs/images/front_view.png) | ![MiniSmartSense Back View](docs/images/back_view.png) |

A compact Wi-Fi desk clock and ambient monitor built on a Wemos D1 Mini and a 0.96-inch I2C OLED screen with four buttons. It displays time, date, indoor temperature and humidity, local weather from Open-Meteo, and animated eyes that react to light, humidity, and time of day.

## Features

- **Reactive eye display:** Runs as the home screen with 12 scaled 128×64 expressions that react to sudden light changes, hand-cover peek-a-boo over the LDR, humidity spikes on the DHT11, top-of-hour events, and late-night hours.
- **Clock and indoor climate:** Syncs time over Wi-Fi NTP at UTC+7 and shifts pixels subtly each minute to limit OLED burn-in.
- **Weather screen:** Pulls current conditions and daily rain probability from Open-Meteo into static buffers so ESP8266 heap usage stays flat.
- **Auto brightness and night sleep:** Scales OLED contrast from the LDR reading and powers the screen down when the room stays dark.

## Hardware

| Subsystem | Component | Role |
| :--- | :--- | :--- |
| Main controller | Wemos D1 Mini with Micro-USB | Runs firmware, NTP sync, and Open-Meteo requests |
| Display and input | 0.96" I2C OLED SSD1315 with 4 buttons | 128×64 screen at address `0x3C` and menu input at 3.3V |
| Indoor climate | DHT11 sensor module | Reads room temperature and humidity with header pins removed |
| Light sensor | 4×5 mm oval LDR and 10 kΩ resistor | Measures ambient light for dimming and eye reactions |
| Power | Micro-USB cable and 5V 1A adapter | Feeds power through the left-side cutout |

### Wiring

| Component | Pin | Wemos D1 Mini | Notes |
| :--- | :--- | :--- | :--- |
| OLED SSD1315 | `GND` / `VCC` | `G` / `3V3` | Use 3.3V only; the board has no onboard regulator |
| OLED SSD1315 | `SCL` / `SDA` | `D1` / `D2` | I2C bus at 400 kHz, address `0x3C` |
| Button `K1` | `K1` | `D6` | Short press cycles screens; hold 2 s pins the screen |
| Button `K2` | `K2` | `D7` | Cycles brightness mode |
| Button `K3` | `K3` | `D3` | Short press changes eye or unit; hold 2 s toggles 24h/12h |
| Button `K4` | `K4` | `D4` | Short press toggles OLED; hold 2 s forces sync |
| DHT11 | `VCC` / `DATA` / `GND` | `3V3` / `D5` / `G` | Wired directly inside the enclosure |
| LDR divider | `A0` | `A0` | `3V3` → `LDR` → `A0` → `10 kΩ` → `G` |

Do not hold `K3` or `K4` during power-up because `D3` and `D4` are ESP8266 boot-strapping pins.

## 3D Printed Enclosure

All four parts are modeled parametrically from scratch in Build123d: a slim rear shell, a solid-backed front bezel with four corner alignment pins for the OLED board, a four-button strip with breakaway bridges, and a plain 65° desk stand.

Recommended FDM print settings for PETG or PLA:
- Nozzle `0.4 mm`, layer height `0.16 mm`
- `3` walls, `15–20%` Gyroid infill
- Supports `OFF` for every part; place the front bezel face-down on a textured PEI sheet
- Print `02_buttons_4x.stl` on the same plate as the stand so PETG cools evenly between layers, then clip the three runner bridges flush with side cutters before assembly

## Quick Start

1. Copy `firmware/include/secrets.example.h` to `firmware/include/secrets.h` and enter your Wi-Fi credentials.
2. Open `firmware/` in PlatformIO. Upload `[env:hw_test]` first to verify I2C, buttons, DHT11, and LDR values over Serial at `115200`, then upload `[env:d1_mini]`.
3. Print the four files in `stl/`.
4. Wire internally with flexible 24–28 AWG cable, insulate the ESP-12F metal shield with Kapton tape, and snap the bezel into the shell.

## Repository Layout

- `firmware/`: PlatformIO project containing `d1_mini` and `hw_test` environments
- `cad/`: Parametric Build123d Python scripts and exported `.step` models
- `stl/`: Ready-to-print `.stl` files including the plain 65° desk stand
- `docs/images/`: Front and back 3D renders

## Credits

The compact form factor draws inspiration from MakerWorld model #2801206 by Leroyd. All CAD geometry in this repository is built from scratch in Build123d. Weather data comes from Open-Meteo, and OLED graphics use U8g2.

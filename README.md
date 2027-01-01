# MiniSmartSense

*Status: Under development (v1)*

A compact Wi-Fi desk clock and ambient monitor built on a Wemos D1 Mini and a 0.96 inch I2C OLED display with four integrated buttons. It shows time, date, indoor temperature and humidity, local weather from Open-Meteo, and animated reactive eyes that respond to ambient light, humidity changes, and time of day.

## Features

- **Reactive eye display:** Default home screen with scaled 128×64 expressions reacting to sudden light changes, hand-cover peek-a-boo over the LDR, humidity spikes on DHT11, top-of-hour events, and late-night hours.
- **Clock and indoor climate:** NTP-synced time (`UTC+7`) alongside indoor temperature and humidity with subtle pixel-shifting to reduce OLED burn-in.
- **Weather screen:** Fetches current conditions and daily rain probability from Open-Meteo using static buffers to avoid heap fragmentation on ESP8266.
- **Auto brightness and night sleep:** Calibrated LDR divider scales display contrast automatically and powers down the OLED when the room stays dark.

## Hardware

| Subsystem | Component | Role |
| :--- | :--- | :--- |
| Main controller | Wemos D1 Mini (ESP8266, Micro-USB) | Runs firmware, Wi-Fi NTP sync, and Open-Meteo requests |
| Display & input | 0.96" I2C OLED (SSD1315) with 4 buttons | 128×64 display (`0x3C`) and menu controls (strictly 3.3V) |
| Indoor climate | DHT11 sensor module | Measures room temperature and humidity (header removed) |
| Light sensor | 4×5 mm oval LDR + 10 kΩ resistor | Measures ambient light for auto-dimming and eye reactions |
| Power | Micro-USB cable + 5V (≥ 1A) adapter | Powers the board from the left side slot |

### Wiring

| Component | Pin | Wemos D1 Mini | Notes |
| :--- | :--- | :--- | :--- |
| OLED SSD1315 | `GND` / `VCC` | `G` / `3V3` | Strictly 3.3V (no onboard regulator) |
| OLED SSD1315 | `SCL` / `SDA` | `D1` / `D2` | I2C bus at 400 kHz, address `0x3C` |
| Button `K1` | `K1` | `D6` | Short press: cycle screens; hold 2s: pin/unpin |
| Button `K2` | `K2` | `D7` | Cycle brightness mode |
| Button `K3` | `K3` | `D3` | Short press: change eye/unit; hold 2s: 24h/12h |
| Button `K4` | `K4` | `D4` | Short press: toggle OLED; hold 2s: force sync |
| DHT11 | `VCC` / `DATA` / `GND` | `3V3` / `D5` / `G` | Wired directly inside the enclosure |
| LDR divider | `A0` | `A0` | `3V3` → `LDR` → `A0` → `10 kΩ` → `G` |

Do not hold `K3` or `K4` while powering on because `D3` and `D4` are ESP8266 boot-strapping pins.

## 3D Printable Enclosure

The enclosure is modeled parametrically from scratch in Build123d as four parts: a slim rear shell (`52.56 × 35.72 × 20.00 mm`), a solid-backed front bezel with four corner alignment pins for the OLED PCB, a four-button strip with breakaway bridges, and a plain detachable 65° desk stand.

Recommended FDM print settings (PETG or PLA):
- Nozzle: `0.4 mm`, layer height: `0.16 mm`
- Walls: `3`, infill: `15–20%` Gyroid
- Supports: `OFF` for all parts (print the front bezel face-down on a textured PEI sheet)
- Print `02_buttons_4x.stl` on the same plate as another part so PETG cools evenly between layers, then clip the three runner bridges flush with side cutters before assembly.

## Quick Start

1. Copy `firmware/include/secrets.example.h` to `firmware/include/secrets.h` and fill in your Wi-Fi credentials.
2. Open `firmware/` in PlatformIO. Build and upload `[env:hw_test]` first if you want to verify I2C, buttons, DHT11, and LDR thresholds over Serial (`115200`), then upload `[env:d1_mini]`.
3. Print the test-fit pack in `stl/print_test/` before committing to the full shell and stand in `stl/print_final/`.
4. Solder directly with flexible 24–28 AWG wire, insulate the ESP-12F metal shield with Kapton tape, and snap the front bezel into the shell.

## Repository Layout

- `firmware/`: PlatformIO project (`d1_mini` main firmware and `hw_test` hardware check mode)
- `cad/`: Parametric Build123d Python scripts and exported `.step` files
- `stl/print_final/`: Complete set of printable `.stl` files (with plain 65° stand)
- `stl/print_test/`: Compact test-fit `.stl` pack for checking clearances before full assembly

## Credits

Compact enclosure form factor inspired by MakerWorld model #2801206 (Leroyd); all CAD geometry in this repository is rebuilt from scratch in Build123d. Weather data provided by Open-Meteo, and OLED rendering powered by U8g2.

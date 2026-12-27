# ArkOS for ESP32 and ESP32-S3

**0.3.0 · Early alpha · In development**

ArkOS is modular firmware for small displays. Choose a desktop at build time and use the same clock, weather, audio, Wi-Fi and Bluetooth services across boards. The firmware runs on Arduino-ESP32 and FreeRTOS. CYD Studio lets you try it on Windows before flashing a device.

[Documentation](https://urlsafe.github.io/ArkOS/) · [0.3.0 pre-release](https://github.com/urlsafe/ArkOS/releases/tag/0.3.0) · [Build a desktop](docs/DESKTOP.md) · [Report an issue](https://github.com/urlsafe/ArkOS/issues)

> Hardware validation is pending. Check your chip, flash capacity, display controller and wiring before flashing. The 16 MB S3 build assumes external SPI modules. An integrated board sold as “CYD S3” may use a different display bus or touch controller.

## Desktops

| Aurora | MA | Settings |
|:---:|:---:|:---:|
| ![Aurora home](docs/screenshots/home.png) | ![MA home](docs/screenshots/ma.png) | ![Settings](docs/screenshots/settings.png) |

- **[Aurora](src/desktops/Aurora)** is the default touch desktop. It has a skippable splash, wallpaper, two pages, a weather widget and a bottom panel.
- **[MA](src/desktops/MA)** (Minimal Aurora) opens directly on the home screen. It keeps the apps and omits animations, wallpaper and the Aurora fonts. M5Stick uses the two-button layout.
- **[Minimal](src/desktops/Minimal/Minimal.cpp)** is a single-file example. Tap to change brightness. BOOT restores full brightness.

## Try it on Windows

Extract [CYD-Studio-win64.zip](https://github.com/urlsafe/ArkOS/releases/download/0.3.0/CYD-Studio-win64.zip) in full and run `CYD-Studio.exe`. The default CYD profile boots Aurora. To try MA, press **Открыть .bin** (Open) and choose `firmware/ArkOS-MA-ili9341.bin`.

Four classic ESP32 profiles execute `.bin` images in QEMU. The three profiles marked **MA · UI** run the desktop's C++ code with simulated drivers for StickC Plus2, StickS3 and ESP32-S3. See the [Studio guide](emulator/README.md) for controls, English translations of the Russian UI and limitations.

## Choose a firmware image

Download [ArkOS-0.3.0.zip](https://github.com/urlsafe/ArkOS/releases/download/0.3.0/ArkOS-0.3.0.zip) for sources, 13 full images and 13 application binaries. Look in `ArkOS/dist/`. Each row below identifies a **full image**. The [hardware guide](docs/HARDWARE.md) covers wiring, calibration, backup and flashing.

| Board and LCD | PlatformIO environment | Full image at 0x0 |
|---|---|---|
| CYD ILI9341 | `cyd_ili9341` | `ArkOS-Aurora-ili9341.bin` |
| CYD ST7789 | `cyd_st7789` | `ArkOS-Aurora-st7789.bin` |
| E32R28T ILI9341 | `e32r28t_ili9341` | `ArkOS-Aurora-e32r28t-ili9341.bin` |
| E32R28T ST7789 | `e32r28t_st7789` | `ArkOS-Aurora-e32r28t-st7789.bin` |
| CYD ILI9341 | `ma` | `ArkOS-MA-ili9341.bin` |
| CYD ST7789 | `ma_st7789` | `ArkOS-MA-st7789.bin` |
| E32R28T ILI9341 | `ma_e32r28t_ili9341` | `ArkOS-MA-e32r28t-ili9341.bin` |
| E32R28T ST7789 | `ma_e32r28t_st7789` | `ArkOS-MA-e32r28t-st7789.bin` |
| CYD ILI9341 | `minimal` | `ArkOS-Minimal-ili9341.bin` |
| S3 16 MB, SPI ILI9341 | `s3_16mb` | `ArkOS-Aurora-s3-16mb-ili9341.bin` |
| S3 16 MB, SPI ILI9341 | `ma_s3_16mb` | `ArkOS-MA-s3-16mb-ili9341.bin` |
| M5StickC Plus2 | `stickc_plus2` | `ArkOS-MA-stickc-plus2.bin` |
| M5StickS3 | `sticks3` | `ArkOS-MA-sticks3.bin` |

Full images overwrite the bootloader, partition table and existing settings in the written range. Use `*-app.bin` at `0x10000` only with an existing compatible bootloader, layout and selected application slot. Back up the device first.

## Build from source

Use Python 3.12 in a virtual environment. Run commands from the directory containing [platformio.ini](platformio.ini). PlatformIO downloads the toolchains and board libraries on first use.

```sh
python -m pip install platformio==6.2.0
python tools/images.py -j 1 cyd_ili9341 ma minimal
python tools/release.py cyd_ili9341 ma minimal
```

Replace the names with your environment from the table. `python tools/images.py --all -j 1` builds the full matrix sequentially. `python -m platformio run -e ma` builds only the PlatformIO outputs in `.pio/build/ma/`. For a new desktop start with the [complete tutorial](docs/DESKTOP.md).

## Use the interface

Swipe left or right on Home, or tap the page indicator. The bottom-left icon opens **Apps** with Network, Audio and System categories. Tap the middle of the panel for Home and the gear for **Settings**. **About ArkOS** contains `This is test!`. BOOT returns to page one. On Stick, B moves forward, holding B moves back, A selects and holding A goes back or home.

| Apps | Wi-Fi keyboard | About ArkOS |
|:---:|:---:|:---:|
| ![Apps by category](docs/screenshots/menu.png) | ![SSID keyboard](docs/screenshots/keyboard.png) | ![Version and test message](docs/screenshots/about.png) |

Wi-Fi uses 2.4 GHz. Enter an SSID, select **Next**, enter the password and select **Join**. A blank password selects an open network. Wi-Fi credentials are held in RAM. After connecting, the device requests network time and uses GeoJS and Open-Meteo for approximate location, weather and UTC offset. See [network privacy and fixed coordinates](docs/API.md#clock-and-weather). Bluetooth starts only on request.

## Developer guides

- [Project structure and implementation](docs/ARCHITECTURE.md) — boot, event order, rendering and background tasks.
- [Create a desktop](docs/DESKTOP.md) — a working example, shared apps, button input and modules.
- [API reference](docs/API.md) — event semantics, service states and limits.
- [Hardware and flashing](docs/HARDWARE.md) — pin maps, board differences and bring-up.
- [CYD Studio](emulator/README.md) — execution modes, controls and packaging.
- [Testing and release](docs/TESTING.md) — reproducible checks and measurements.

## Licenses

ArkOS firmware and documentation: [MIT](LICENSE). Poppins: [SIL OFL](tools/fonts/Poppins-OFL.txt). CYD Studio: [GPL-2.0-or-later](emulator/LICENSE), derived in part from [Wontfallo/CYD-Emulator](https://github.com/Wontfallo/CYD-Emulator). See [Studio credits](emulator/README.md#sources-and-licenses) for QEMU and other components. Weather data by [Open-Meteo](https://open-meteo.com/) and location by [GeoJS](https://www.geojs.io/).

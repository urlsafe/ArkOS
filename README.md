# ArkOS for ESP32 and ESP32-S3

**English** · [Русский](README.ru.md)

**0.5.0-dev · Early alpha · In development**

ArkOS is modular firmware for CYD, ESP32-S3 and M5Stick. Flash Installer once, choose a Lua desktop and install apps from ArkStore. The core runs on Arduino-ESP32 and FreeRTOS and provides clock, weather, audio, Wi-Fi and Bluetooth services. CYD Studio runs classic ESP32 images on Windows.

[Install from your browser](https://urlsafe.github.io/ArkOS/install.html) · [Desktop shop](https://urlsafe.github.io/ArkOS/shop.html) · [Documentation](https://urlsafe.github.io/ArkOS/) · [0.4.0 pre-release](https://github.com/urlsafe/ArkOS/releases/tag/0.4.0) · [Report an issue](https://github.com/urlsafe/ArkOS/issues)

> This guide covers the development build. The 0.4.0 downloads predate ArkStore. Online installs need the matching catalogs on GitHub Pages. Hardware validation is pending. Check your chip, flash capacity, display controller and wiring before flashing. The 16 MB S3 build assumes external SPI modules. An integrated board sold as “CYD S3” may use a different display bus or touch controller.

> We recommend a microSD card of at least 512 MB for apps and other stored data.

[First steps with EasyWave](docs/START.md) · [Hardware report](https://github.com/urlsafe/ArkOS/issues/new/choose)

With a configured reader, ArkOS saves apps, desktops, settings, backups and encrypted Wi-Fi networks on microSD. Without a usable card this profile runs in RAM. Stock M5Stick builds without card pins use flash. Back up the card and device keys separately.

## Start with ArkOS-Installer

**Language:** BinInstaller, CYD Studio and SYA! use the system language (Russian or English, with English as the fallback). On your board, choose **Settings → Appearance → Language**. ArkOS saves the selection for the system and current bundled apps and desktops. The default is English. Update older installed packages to pick up translations. The documentation site remembers the **ENG / RUS** selection at the bottom of each page.

1. On Windows x64, [download BinInstaller.exe](https://urlsafe.github.io/ArkOS/BinInstaller.exe), [check its SHA-256](https://urlsafe.github.io/ArkOS/BinInstaller-SHA256.txt) and follow the [USB guide](docs/BININSTALLER.md). You can also back up your board and use [Web Serial](https://urlsafe.github.io/ArkOS/install.html) in desktop Chrome or Edge, or flash the matching full Installer image at `0x0`.
2. Insert the FAT32 card with power off. Wait for **Check → ArkOS → hi → Setting Aurora**. Choose **EasyWave** offline. MinimalAurora (Old) is also built in; get Aurora (Old) from **Desktop shop**. On Stick, B moves and A selects.
3. The saved desktop starts automatically after a short menu on subsequent boots. Open **Settings → Desktops** or hold A on Stick Home to switch. You can also [send a local file over USB](https://urlsafe.github.io/ArkOS/shop.html#transfer).

**Recovery:** Press BOOT three times during **Check** to skip the remaining checks and suppress Installer auto-start for one boot. Press twice while **ArkOS** is visible for read-only **SafeMod**. Use A on Stick. [Startup, diagnostic codes and optional sensors](docs/INSTALLER.md#startup-and-safemod).

Each `.adesk` contains readable Lua source. It draws the interface, handles input, keeps state and schedules its own updates. For example, [Ember](desktops/ember.adesk) implements a stopwatch entirely in the file. ArkOS supplies drawing primitives and system apps. Install only code you trust. The [shell guide](docs/INSTALLER.md) includes a working example, the Lua API and recovery instructions.

## Install Calculator

1. In EasyWave open **Settings → Connect Wi-Fi → Connect Wi-Fi**. Choose a 2.4 GHz network and enter the password. For hidden networks enter the SSID manually.
2. Select **ArkStore → Calculator**. Review the author and SHA-256 prefix. Confirm only if you trust the package. Return Home.
3. Open **Calculator** from its new shortcut. Try `12 + 34 =`. Close with **×** or hold A on Stick. In RAM mode changes expire on restart.

**Apps** lists all installed packages. Select an app to open or remove it. Select it again in ArkStore to update it. See the [ArkStore and .apa guide](docs/APPS.md) for the file format, an example and offline testing.

## Desktops

| EasyWave | Settings | Password |
|:---:|:---:|:---:|
| ![EasyWave](docs/screenshots/wave-home.png) | ![EasyWave](docs/screenshots/wave-settings.png) | ![Wi-Fi](docs/screenshots/wave-keyboard.png) |

- **[EasyWave](desktops/easywave.adesk)** — vertical navigation, a clock with seconds and a masked keyboard.
- **Old · [Aurora](desktops/aurora.adesk)** uses a skippable splash, wallpaper, app shortcuts, a weather widget and a bottom panel on touch boards.
- **Old · [MinimalAurora](desktops/minimalaurora.adesk)** opens directly on Home. It keeps all the apps and skips animations and wallpaper. Each shell implements its own two-button interface on Stick.
- **[Terminal](desktops/terminal.adesk)** has a command palette and live diagnostics. **[Ember](desktops/ember.adesk)** pairs audio shortcuts with a stopwatch.
- The screenshots above show EasyWave in CYD Studio.
- **[Minimal](src/desktops/Minimal/Minimal.cpp)** is a single-file example. Tap to change brightness. BOOT restores full brightness.

## Desktop tools

**[BinInstaller](docs/BININSTALLER.md)** automatically downloads and verifies every firmware image. Choose the board, display, firmware and USB port to back up and flash a device. Download CYD Studio and SYA! from the same window without connecting a board. Linux x64 and macOS ARM64 builds include BinInstaller and the Studio UI previews.

**[SYA! · SetYourArk!](docs/SYA.md)** is the experimental USB manager for physical devices. Inspect the system, install local apps, redirect module shortcuts and run ArkOS without a desktop. The guide covers [RunRun and ZsaSH](docs/SYA.md#startup-and-recovery), including the limits of firmware rollback. [Download the Windows x64 installer](https://urlsafe.github.io/ArkOS/SYA-Setup-win64.exe).

Extract the matching `CYD-Studio-win64.zip` in full and run `CYD-Studio.exe`. Choose **CYD 320x240 / EasyWave · UI** or **M5StickC Plus2 / EasyWave · UI** to try the new interface without QEMU. To execute firmware, press **Open .bin** and choose `firmware/ArkOS-Installer-ili9341.bin`. The **MA · UI** profiles provide a simulated ArkStore with a local copy of Calculator.

Four classic ESP32 profiles execute `.bin` images in QEMU. The three profiles marked **MA · UI** run the desktop's C++ code with simulated drivers for StickC Plus2, StickS3 and ESP32-S3. See the [Studio guide](emulator/README.md) for controls and limitations.

## Choose a firmware image

BinInstaller caches 27 full images and 27 application binaries under **My files**. All 14 Installer targets support `.adesk` desktops and `.apa` apps. Standalone Aurora and MA support `.apa` apps with a fixed native desktop. Minimal is a small C++ example without a package host. The [hardware guide](docs/HARDWARE.md) covers wiring, calibration, backup and flashing.

The [experimental catalog](docs/boards.csv) also lists 187 PlatformIO definitions for custom external ST7789 + A/B + microSD builds. These are **not 187 confirmed compatible devices**. See the [generator and wiring limits](docs/HARDWARE.md#microsd-and-experimental-hardware).

| Board and LCD | PlatformIO environment | Full image at 0x0 |
|---|---|---|
| CYD ILI9341 | `arkos` | `ArkOS-Installer-ili9341.bin` |
| CYD ST7789 | `arkos_st7789` | `ArkOS-Installer-st7789.bin` |
| E32R28T ILI9341 | `arkos_e32r28t_ili9341` | `ArkOS-Installer-e32r28t-ili9341.bin` |
| E32R28T ST7789 | `arkos_e32r28t_st7789` | `ArkOS-Installer-e32r28t-st7789.bin` |
| S3 16 MB, SPI ILI9341 | `arkos_s3_16mb` | `ArkOS-Installer-s3-16mb-ili9341.bin` |
| M5StickC Plus2 | `arkos_stickc_plus2` | `ArkOS-Installer-stickc-plus2.bin` |
| M5StickC Plus2 + external microSD · experimental | `arkos_stickc_plus2_sd` | `ArkOS-Installer-stickc-plus2-sd.bin` |
| M5StickS3 | `arkos_sticks3` | `ArkOS-Installer-sticks3.bin` |
| M5Stack Cardputer · experimental | `arkos_cardputer` | `ArkOS-Installer-cardputer.bin` |
| M5StickC Plus · experimental | `arkos_stickc_plus` | `ArkOS-Installer-stickc-plus.bin` |
| LilyGO T-Embed · experimental | `arkos_t_embed` | `ArkOS-Installer-t-embed.bin` |
| Waveshare ESP32-S3-LCD-1.47 · experimental | `arkos_waveshare_s3_lcd_147` | `ArkOS-Installer-waveshare-s3-lcd-147.bin` |
| ESP32 ST7789 A/B · experimental | `arkos_buttons_esp32` | `ArkOS-Installer-buttons-esp32.bin` |
| ESP32-S3 ST7789 A/B · experimental | `arkos_buttons_s3` | `ArkOS-Installer-buttons-s3.bin` |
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

Full images overwrite the bootloader, partition table and existing settings in the written range. All package hosts need the `desks` partition. Back up the board and use a full image when migrating from an older standalone build. Use `*-app.bin` at `0x10000` only with a compatible bootloader, layout and selected application slot.

## Build from source

Use Python 3.12 in a virtual environment. Run commands from the directory containing [platformio.ini](platformio.ini). PlatformIO downloads the toolchains and board libraries on first use.

```sh
python -m pip install platformio==6.2.0
python tools/images.py -j 1 arkos
python tools/release.py arkos
```

Replace the names with your environment from the table. `python tools/images.py --all -j 1` builds the full matrix sequentially. `python -m platformio run -e ma` builds only the PlatformIO outputs in `.pio/build/ma/`. For a new desktop start with the [Lua tutorial](docs/INSTALLER.md#create-a-shell).

## Use the interface

- **Settings** groups Wi-Fi, Bluetooth, speaker, microphone, time and weather, appearance and About ArkOS. **Appearance** saves a theme, backlight level and Home widget preference. In Installer, **Desktops** returns to the desktop selector.
- **Notifications:** drag down from the top edge to see time, radio status and weather. Swipe up or tap **×** to return to the same screen, including the Wi-Fi editor or a running app.
- **Stick:** B advances, hold B for the previous item, A selects and holding A goes back. Select **Alerts** for notifications. Custom shells can define their own shortcuts.

| Apps | Wi-Fi keyboard | Notifications |
|:---:|:---:|:---:|
| ![Apps and ArkStore](docs/screenshots/menu.png) | ![SSID keyboard](docs/screenshots/keyboard.png) | ![Notification panel](docs/screenshots/notifications.png) |

Wi-Fi uses 2.4 GHz. Pick a network, enter its password and select **Join**. Leave the password blank for an open network. **Hidden** lets you enter an SSID manually. ArkOS saves up to four networks using AES-256-GCM and reconnects to the last network on startup. RAM mode skips saving. After connecting, the device requests network time and uses GeoJS and Open-Meteo for approximate location, weather and UTC offset. See [network privacy and fixed coordinates](docs/API.md#clock-and-weather). Bluetooth starts only on request.

## Developer guides

- [Project structure and implementation](docs/ARCHITECTURE.md) — boot, event order, rendering and background tasks.
- [Create an .adesk desktop](docs/INSTALLER.md) — Lua callbacks, USB transfer, recovery and publishing.
- [Create an .apa app](docs/APPS.md) — ArkStore, Lua app lifecycle and testing.
- [Build a native desktop](docs/DESKTOP.md) — a C++ example, shared apps, button input and modules.
- [API reference](docs/API.md) — event semantics, service states and limits.
- [Hardware and flashing](docs/HARDWARE.md) — pin maps, board differences and bring-up.
- [CYD Studio](emulator/README.md) — execution modes, controls and packaging.
- [Testing and release](docs/TESTING.md) — reproducible checks and measurements.

## Licenses

The packaged [BinInstaller](docs/BININSTALLER.md) includes esptool and is distributed under [GPL-2.0-or-later](emulator/LICENSE). Its original ArkOS source files remain available under MIT.

Installer, Aurora and MA include [Lua 5.4.8](lib/ArkLua/README.md), copyright © 1994–2025 Lua.org, PUC-Rio, under the [MIT license](lib/ArkLua/src/lua.h).

ArkOS firmware and documentation: [MIT](LICENSE). Poppins: [SIL OFL](tools/fonts/Poppins-OFL.txt). CYD Studio: [GPL-2.0-or-later](emulator/LICENSE), derived in part from [Wontfallo/CYD-Emulator](https://github.com/Wontfallo/CYD-Emulator). See [Studio credits](emulator/README.md#sources-and-licenses) for QEMU and other components. Weather data by [Open-Meteo](https://open-meteo.com/) and location by [GeoJS](https://www.geojs.io/).

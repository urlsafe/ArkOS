# ArkOS for ESP32 CYD

> Firmware core for ESP32 with a 320×240 display and XPT2046 resistive touchscreen

ArkOS launches the selected desktop, delivers events to it, and provides shared services. Built with PlatformIO, Arduino-ESP32, and FreeRTOS.

---

## Table of Contents

- [Desktops](#desktops)
- [Which Image to Choose](#which-image-to-choose)
- [Aurora](#aurora)
- [Building](#building)
- [Custom Desktop](#custom-desktop)
- [Project Structure](#project-structure)
- [Testing Without Hardware](#testing-without-hardware)

---

## Desktops

| Desktop | Description |
|---|---|
| **Aurora** | Standard desktop with boot splash, clock, and bottom panel |
| **Minimal** | Standalone single-file example |

> ⚠️ **Warning:** The desktop is selected **at compile time**. Changing the desktop on the device requires flashing new firmware.
>
> 🔒 All modules run in the same address space — only link trusted code.

| Aurora Boot | Desktop | Settings |
|:---:|:---:|:---:|
| ![ArkOS splash](docs/screenshots/boot.png) | ![Aurora desktop](docs/screenshots/home.png) | ![Settings window](docs/screenshots/settings.png) |

Screenshots were captured in the CYD emulator with ILI9341. The same screens and touch controls were verified on a virtual E32R28T with ST7789. Touch calibration and physical display colors may vary by board revision.

---

## Which Image to Choose

For the first flash via **ESP Flash Download Tool** or **esptool**, select **one full image** and flash it at address **`0x0`**.

> 💡 **Note:** A full image contains the bootloader, partition table, `boot_app0`, and the application. It **overwrites the NVS area** with settings from the previous firmware. Back up any needed data before flashing.

| Board | Display | PlatformIO Environment | Full Image in `dist/` |
|---|---|---|---|
| ESP32-2432S028R (CYD) | ILI9341 | `cyd_ili9341` | `ArkOS-Aurora-ili9341.bin` |
| ESP32-2432S028R (CYD) | ST7789 | `cyd_st7789` | `ArkOS-Aurora-st7789.bin` |
| E32R28T / Freenove | ILI9341 | `e32r28t_ili9341` | `ArkOS-Aurora-e32r28t-ili9341.bin` |
| E32R28T / Freenove | ST7789 | `e32r28t_st7789` | `ArkOS-Aurora-e32r28t-st7789.bin` |
| ESP32-2432S028R, Minimal example | ILI9341 | `minimal` | `ArkOS-Minimal-ili9341.bin` |

> 📌 **App-only images:** `*-app.bin` files contain only the application. Flash them at **`0x10000`** if a compatible bootloader and the `huge_app.csv` partition table are already installed.

**Build parameters:** ESP32, 4 MB flash, DIO, 40 MHz, 3 MB application partition. Files in `dist/` are generated locally or available as GitHub Actions build artifacts.

### Example: Flashing an Image

For a classic CYD with ILI9341. Replace the port and filename with your own:

```sh
python -m pip install "esptool>=4.5,<5"
python -m esptool --chip esp32 --port COM5 --baud 460800 write_flash 0x0 dist/ArkOS-Aurora-ili9341.bin
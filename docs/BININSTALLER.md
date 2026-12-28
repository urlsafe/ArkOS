# BinInstaller for Windows x64

**ArkOS 0.5.0-dev · Early alpha · In development**

[Download BinInstaller.exe](https://urlsafe.github.io/ArkOS/BinInstaller.exe) · [SHA-256](https://urlsafe.github.io/ArkOS/BinInstaller-SHA256.txt) · [Web Serial alternative](https://urlsafe.github.io/ArkOS/install.html)

BinInstaller downloads all 40 ArkOS binaries, flashes a selected board over USB and offers separate downloads for CYD Studio and SYA!. The portable Windows app includes esptool. No Python installation is required. The interface is in Russian; the steps below translate its controls. Hardware validation is pending.

![BinInstaller showing a CYD with ILI9341 and the Installer profile](screenshots/bininstaller.png)

*Example with a simulated COM5 selection. The port name depends on your USB bridge.*

## First launch

1. Compare `Get-FileHash .\BinInstaller.exe -Algorithm SHA256` with the published checksum. The development executable is unsigned.
2. Run `BinInstaller.exe` with an internet connection. Leave about 100 MB free for firmware, plus space for flash backups and optional downloads. You can connect the board later.
3. Wait for **40 файлов проверено** (40 files verified). **Мои файлы** (My files) opens `%LOCALAPPDATA%\ArkOS\BinInstaller`. The version folder contains 20 merged images, their 20 application images and `catalog.json`.

At startup the app reads the matching version catalog over HTTPS from GitHub Pages. It checks sizes and SHA-256, downloads missing or changed files and verifies each full image against its application binary and board profile. **Проверить файлы** (Check files) repeats this process. If a transfer fails, choose **Повторить загрузку** (Retry). A complete verified cache works offline when the catalog is unreachable. The development catalog can change on each deployment.

## Flash a board

1. Identify the exact board and display using the [wiring guide](HARDWARE.md). USB cannot distinguish a CYD from an E32R28T or identify a display controller. The 16 MB ESP32-S3 profile requires an external SPI ILI9341 and XPT2046 with the documented wiring.
2. Close SYA!, Web Serial and serial monitors. Connect one board using a data cable. Choose **Плата и контроллер экрана** (board and display) and **Прошивка** (firmware). Start with **Installer** for downloadable desktops and offline MinimalAurora. See the [profile table](../README.md#choose-a-firmware-image) for standalone builds.
3. Choose **Обновить порты** (Refresh ports), then select the correct **USB-порт** (COM port). If you have connection problems, check the driver and boot mode and try 115200 baud.
4. Click **Прошить устройство…** (Flash device). Check the port, board and filename before confirming. BinInstaller rejects mismatched chips and flash sizes, secure download mode, Secure Boot and flash encryption. It saves and checks a full backup in `backups` under My files before writing. **Keep backups private:** they can contain credentials and settings.
5. Leave USB connected until verification finishes. Reading the entire flash can take several minutes. The full image at `0x0` replaces the bootloader, partition table, firmware and settings in its range. Saved packages outside that range may survive. BinInstaller never writes `*-app.bin` directly. For supported app-slot updates see [SYA!](SYA.md).

The board resets after verification. If writing was interrupted, keep the backup, check the cable and power, and follow the board's [download-mode instructions](HARDWARE.md#back-up-and-flash) before retrying. Do not erase the whole chip to fix a blank screen.

## Download the Windows tools

- **Скачать CYD Studio** saves the verified portable ZIP. Extract the entire archive and open `CYD-Studio.exe`. See the [emulator guide](../emulator/README.md).
- **Скачать SYA!** saves the verified setup EXE. Run it when ready to manage a physical board. See [USB and recovery](SYA.md).

Choose a destination in the Save dialog. Neither tool starts automatically. No board is needed to download them.

## Build and distribution

From the source root on Windows x64 with Python 3.12 and Tk:

```powershell
python -m pip install -r bininstaller/requirements.txt
python bininstaller/test_installer.py -v
python bininstaller/build.py
```

The build runs an offline smoke test on `dist/BinInstaller.exe`. The planned 0.5.0 release has one manually uploaded asset: `BinInstaller.exe`. The 40 binaries, Studio ZIP and SYA! setup stay on Pages in `downloads/<version>/` alongside the generated catalog. Keep published version directories available when moving to a newer version. The existing 0.4.0 release is independent. See [site and distribution checks](TESTING.md#build-the-documentation).

The [client source](../bininstaller) is available with the repository. The packaged app uses [esptool 5.7.0](https://github.com/espressif/esptool/tree/v5.7.0) under [GPL-2.0-or-later](../emulator/LICENSE), [esp-pylib](https://pypi.org/project/esp-pylib/1.2.1/), [pySerial](https://github.com/pyserial/pyserial/tree/v3.5), CPython and Tcl/Tk. [PyInstaller](https://pyinstaller.org/) builds the executable.

# BinInstaller · Windows x64 / Linux x64 / macOS ARM64

> We recommend a microSD card of at least 512 MB for apps and other stored data.

**ArkOS 0.5.0-dev · Early alpha · In development**

[Download BinInstaller.exe](https://urlsafe.github.io/ArkOS/BinInstaller.exe) · [SHA-256](https://urlsafe.github.io/ArkOS/BinInstaller-SHA256.txt) · [Web Serial alternative](https://urlsafe.github.io/ArkOS/install.html)

BinInstaller downloads and verifies 54 firmware files. Choose the USB port and press **Detect** to restart the board and read its chip, capacity and previous ArkOS profile where available. Confirm the display and wiring yourself. Physical board tests are pending.

[Linux x64](https://urlsafe.github.io/ArkOS/downloads/0.5.0-dev/BinInstaller-linux) · [macOS ARM64](https://urlsafe.github.io/ArkOS/downloads/0.5.0-dev/BinInstaller-macos) · [SHA-256](https://urlsafe.github.io/ArkOS/downloads/0.5.0-dev/SHA256SUMS.txt)

Verify the digest with `sha256sum` or `shasum -a 256`. Give the verified file execute permission with `chmod +x BinInstaller-linux` or `chmod +x BinInstaller-macos`. These development builds are unsigned. Use your OS security policy. On Linux check serial port permissions.

![BinInstaller showing a CYD with ILI9341 and the Installer profile](screenshots/bininstaller.png)

*Example with a simulated COM5 selection. The port name depends on your USB bridge.*

## First launch

1. Compare `Get-FileHash .\BinInstaller.exe -Algorithm SHA256` with the published checksum. The development executable is unsigned.
2. Run `BinInstaller.exe` with an internet connection. Leave about 150 MB free for firmware, plus space for flash backups and optional downloads. You can connect the board later.
3. Wait for **54 files verified**. **My files** opens the `ArkOS/BinInstaller` directory under `%LOCALAPPDATA%` on Windows, `~/.local/share` or `$XDG_DATA_HOME` on Linux, and `~/Library/Application Support` on macOS. The version folder contains 27 merged images, their 27 application images and `catalog.json`.

At startup the app reads the matching version catalog over HTTPS from GitHub Pages. It checks sizes and SHA-256, downloads missing or changed files and verifies each full image against its application binary and board profile. **Check files** repeats this process. If a transfer fails, choose **Retry download**. A complete verified cache works offline when the catalog is unreachable. The development catalog can change on each deployment.

## Flash a board

1. Identify the exact board and display using the [wiring guide](HARDWARE.md). USB cannot distinguish a CYD from an E32R28T or identify a display controller. The 16 MB ESP32-S3 profile requires an external SPI ILI9341 and XPT2046 with the documented wiring.
2. Close SYA!, Web Serial and serial monitors. Connect one board using a data cable. Choose **Board and display controller** and **Firmware**. Start with **Installer** for downloadable desktops and offline EasyWave. See the [profile table](../README.md#choose-a-firmware-image) for standalone builds.
3. Choose **Refresh ports**, then select the correct **USB port**. If you have connection problems, check the driver and boot mode and try 115200 baud.
4. Click **Flash device…**. Check the port, board and filename before confirming. BinInstaller rejects mismatched chips and flash sizes, secure download mode, Secure Boot and flash encryption. It saves and checks a full backup in `backups` under My files before writing. **Keep backups private:** they can contain credentials and settings.
5. Leave USB connected until verification finishes. Reading the entire flash can take several minutes. The full image at `0x0` replaces the bootloader, partition table, firmware and settings in its range. Saved packages outside that range may survive. BinInstaller never writes `*-app.bin` directly. For supported app-slot updates see [SYA!](SYA.md).

The board resets after verification. If writing was interrupted, keep the backup, check the cable and power, and follow the board's [download-mode instructions](HARDWARE.md#back-up-and-flash) before retrying. Do not erase the whole chip to fix a blank screen.

**Restore previous data…** takes a full `.bin` and the matching `.json` from `backups`. The app checks the SHA-256, MAC, chip and size, backs up the current device, writes the previous flash and reads it back. The `.files` directory contains extracted data partitions for inspection. Keep all copies private. Compatible reinstalls with the same ArkOS marker and identical partition table preserve the NVS key partition. Web Serial and other full writes can erase those keys.

**microSD** uses a card reader. Select the card root for backup, then `microSD.json` and a blank card for recovery. The copy includes ArkOS records and checksums only. It is separate from the USB backup. Keep both together.

## Download tools

- **Download CYD Studio** saves the verified portable ZIP. Extract the entire archive and open `CYD-Studio.exe`. See the [emulator guide](../emulator/README.md). On Linux and macOS extract the `.tar.gz` and run `python3 emulator/studio.py` from CYD-Studio with Python 3.12 and Tk.
- **Download SYA!** saves the verified setup EXE. Run it when ready to manage a physical board. See [USB and recovery](SYA.md).

Choose a destination in the Save dialog. Neither tool starts automatically. No board is needed to download them.

## Build and distribution

From the source root on Windows x64 with Python 3.12 and Tk:

```powershell
python -m pip install -r bininstaller/requirements.txt
python bininstaller/test_installer.py -v
python bininstaller/build.py
```

The build runs an offline smoke test. The planned 0.5.0 release has one manually uploaded asset: `BinInstaller.exe`. The 54 firmware binaries, native tools and generated catalog are served from `downloads/<version>/` on Pages. Keep published version directories available when moving to a newer version. The existing 0.4.0 release is independent. See [site and distribution checks](TESTING.md#build-the-documentation).

The [client source](../bininstaller) is available with the repository. The packaged app uses [esptool 5.7.0](https://github.com/espressif/esptool/tree/v5.7.0) under [GPL-2.0-or-later](../emulator/LICENSE), [esp-pylib](https://pypi.org/project/esp-pylib/1.2.1/), [pySerial](https://github.com/pyserial/pyserial/tree/v3.5), CPython and Tcl/Tk. [PyInstaller](https://pyinstaller.org/) builds the executable.

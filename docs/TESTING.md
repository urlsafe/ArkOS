# Testing and release

> We recommend a microSD card of at least 512 MB for apps and other stored data.
>
> [Card setup and recovery](START.md)

Run commands from the project root with Python 3.12. Use a normal interpreter with assertions enabled. The tests separate C++ logic, virtual ESP32 execution, Windows packaging and physical hardware checks. Each answers a different question.

## Host and build checks

```sh
python -m pip install platformio==6.2.0
python tools/test_host.py
python tools/images.py --all -j 1
python tools/release.py
```

`tools/test_host.py` uses GCC and G++ with C++17 and a checksum-pinned cJSON copy. No board is required. Tests cover XPT2046 release during each conversion, debounce, gestures, module ordering, Wi-Fi transitions, ICMP completion and cancellation, SPP, BLE queues, speaker and mic state, I²S buffering, malformed JSON and stale HTTPS responses. They exercise both Stick builds, the touch keyboard's 95 printable ASCII characters, field limits and 100 SSID/password round trips.

`tools/images.py` runs PlatformIO, merges the boot components and compares each written range with its input. Use `-j 1` and run large jobs sequentially on low-memory PCs. After changing a build flag allow PlatformIO to clean affected outputs. The optional `--keep-build` suppresses automatic cleaning while iterating on source code.

`tools/release.py` checks the image headers, checksums, partition bounds, binary contents and expected ELF symbols. Pass environment names for a partial check, e.g. `python tools/release.py arkos arkos_sticks3`. With no arguments it verifies the complete set and produces `dist/ArkOS-<version>.zip` and `dist/SHA256SUMS.txt`. Rebuild after code or configuration changes; a matching version string alone cannot establish freshness.

Run `python tools/boards.py --check` after installing the pinned PlatformIO platform. This validates the 187-entry experimental index, generated markers and rejected GPIO assignments. CI also compiles one custom ESP32 and one ESP32-S3 pin map with `--build -j 1`. These checks do not establish electrical compatibility or support for onboard peripherals; see [custom board wiring](HARDWARE.md#microsd-and-experimental-hardware).

Installer host tests exercise the real package parser, HTTP response handler and selection logic with simulated NVS, a digest fixture, button input and HTTP responses. They cover broken files, offline recovery, shop pagination, mirror fallback, failed writes and USB timeout. ArkStore tests install Calculator, launch it on both shells, check decimal arithmetic, update, remove, fill all six slots and exercise interpreter limits and restoration. Confirm the deployed catalogs and packages separately against `python tools/desks.py` output in `.pio/desktops/` and `.pio/apps/`.

The boot fixtures simulate a stalled check, button bounce and holds, timer wrap, invalid images, corrupt Lua, low resources, SafeMod, sensor setup, unknown IDs and failed writes. Check all button timings, the two I2C addresses, power behavior and the panel on physical hardware before relying on recovery in the field.

Both Installer fixtures also run `--system`: first and repeat setup, provider failure, damaged configuration, runtime and file rollback, headless timeouts, reconnect and rejected USB transfers. The full QEMU Installer scenario sends a real `.apa` over SYA! and reads the installed slot back. See the [Windows client checks](SYA.md#build-the-windows-client). Test OTA first on a spare dual-slot board with a full backup. Check power loss during transfer, rollback after a reset before confirmation and acceptance after a healthy boot. A passing host test does not establish bootloader behavior on hardware.

The OTA host fixture rejects a second writer and injects begin, write, validation and boot-slot-selection errors. It checks that failed or cancelled transfers leave the running slot selected and allow a fresh transfer. These are simulated ESP-IDF operations, not a physical flash or power-loss test.

## Virtual boards

On Windows x64, build the [Studio dependencies](../emulator/README.md#build-from-source) first. Install Pillow for pixel comparison and captures. Use an interactive Windows session for GUI tests.

```powershell
python -m pip install Pillow==13.0.0 esp-idf-nvs-partition-gen==0.4.0
python emulator/build.py --fetch
python emulator/test_device.py -v
python emulator/test_preview.py --out .pio/screenshots/preview
python emulator/test_wave.py --out .pio/screenshots/easywave
python tools/test_boards.py
python tools/test_cyd.py emulator dist/ArkOS-Installer-ili9341.bin --safe --out .pio/screenshots/safe
python tools/test_cyd.py emulator dist/ArkOS-Installer-ili9341.bin --installer --headless --out .pio/screenshots/headless
python tools/test_panels.py
python tools/test_cyd.py emulator dist/ArkOS-Installer-ili9341.bin --installer --calculator --out .pio/screenshots/apps
python emulator/test_studio.py --out .pio/screenshots/gui
```

- `test_device.py` compares the C/Python structures, fills the input queue, crosses the mouse timer wrap and checks that rejected images cannot overwrite saved virtual flash.
- `test_preview.py` switches among the MA profiles, opens the keyboard, simulates Wi-Fi and installs Calculator on both Sticks and the S3 touch profile. It checks A/B clicks and holds on Stick and resumes Calculator after opening notifications on touch. It must create no virtual flash.
- `test_wave.py` runs the native EasyWave builds at 320×240 and 240×135 without Tk or QEMU. It checks ENG/RUS, settings navigation, Wi-Fi selection, immediate password entry and masking. Unix CI uses the software renderer; Windows uses GDI. Neither test validates a physical panel or radio.
- `test_boards.py` launches 13 classic ESP32 images in separate QEMU processes. It runs the full keyboard scenario on ILI9341 Aurora and MA, checks six variants with swipes and Settings, and verifies brightness on Minimal. The four Installer scenarios test Wi-Fi navigation, offline setup, the real SHA-256 check over UART, a rejected update and a fresh QEMU process using the same flash. To isolate the default Installer run `python tools/test_boards.py arkos`.
- `--safe` presses BOOT three times on Check and twice on ArkOS, then checks that the isolated view ignores both Installer and SYA! USB commands. The default Installer run also submits a busy loop and a syntax error and confirms the saved Aurora still starts.
- `--installer --headless` disables the desktop over USB, starts a new process with the same flash, presses BOOT and exercises the search timeout, black screen, heartbeat loss and reconnection. Only the temporary virtual board is affected.
- `test_panels.py` compares the startup banners, Installer screens, Home, notifications, restored Home and Settings across matching desktops. It masks time and date. Run the full board matrix first.
- `--calculator` writes the package into an isolated virtual NVS partition using the ESP-IDF generator. It compares the pixels for `2 + 3 =` with `5` and checks notification dismissal. On Installer it switches to Russian and checks that Calculator keeps its language across desktop changes and a restart. Use hardware to test network delivery.
- `test_studio.py` drives the Tk GUI, verifies pixel transfer and touch timing, cancels a dragged key, saves a PNG, tests BOOT and reset, and loads the standalone Minimal application.

## Measuring responsiveness

| Standalone Aurora startup | Firmware and desktop identification |
|:---:|:---:|
| ![Aurora splash](screenshots/boot.png) | ![Settings → About ArkOS](screenshots/about.png) |

Use `python tools/test_cyd.py emulator dist/ArkOS-Aurora-ili9341.bin --typing --noise 24` for an isolated test. The script types `qwertyui` slowly, clears it, then queues eight 42 ms contacts with 20 ms gaps. It compares the input-field pixels and checks masking by rendering different passwords of equal length. The simulated sensor adds independent noise to ADC samples.

A 320 × 240 screen has 76,800 pixels. The virtual CYD reports pixel writes for each swipe. The Stick test counts fill areas using host drivers. These figures describe drawing work. Wall time depends on host load, and neither virtual milliseconds nor fill counts predict physical frame rate. Run one VM at a time. Capture UART and repeat in isolation if the guest watchdog resets under load.

## Package the Windows app

```powershell
python emulator/build.py --portable
python emulator/test_portable.py
python tools/verify_archives.py
```

The portable test extracts `dist/CYD-Studio-win64.zip` in a temporary directory, verifies 13 bundled firmware files, boots the actual EXE using isolated flash, compares the LCD with the reference image, clicks the gear and checks Settings and clean exit. Keep the GUI visible and the mouse free. The test briefly moves the cursor to the gear and restores its original position.

The last command checks both ZIPs for damaged entries, compares their sources and firmware against the working tree and writes `dist/ARCHIVES-SHA256.txt`. Run it after packaging both archives from the same revision. The firmware build uses [sdk_paths.py](../tools/sdk_paths.py) to keep the developer's home directory out of Arduino HAL diagnostic strings.

After building Studio on Linux or macOS, run `python tools/verify_archives.py --unix linux` or `--unix macos` on that host. It checks the actual `.tar.gz` against the working tree, including all seven native libraries, their binary format and pinned dependencies. The standard archive must contain no native QEMU libraries, duplicate entries, links or local device state. CI runs this before uploading. `python tools/test_archives.py -v` tests the validator offline with temporary fixtures; it does not create or validate a distributable Unix build.

Build [SYA!](SYA.md#build-the-windows-client) and [BinInstaller](BININSTALLER.md#build-and-distribution) before preparing the complete site. Run `python tools/test_locale.py` with the BinInstaller dependencies to check all three Windows interfaces under simulated English and Russian display languages. The BinInstaller tests use synthetic images and simulated serial operations to check cache repair, offline reuse, optional downloads, cancellation, target checks, backup failure and write verification. Test on a spare physical board before claiming hardware support.

## Build the documentation

```sh
python -m pip install -r docs/site/requirements.txt
python tools/site.py
python -m http.server 8000 --bind 127.0.0.1 --directory .pio/site
```

Open `http://127.0.0.1:8000/`. The generator converts the repository Markdown to static HTML, checks local links and anchors, copies screenshots, builds the search index and generates Web Serial manifests for available Installer images. `python tools/site.py --require-firmware --require-sya --require-bininstaller --require-unix` requires all 27 image pairs, 14 Installer manifests, the three Windows downloads and four Linux/macOS downloads. On pushes to `main` the Pages workflow calls the firmware matrix and host tests, builds the desktop tools, generates the versioned download catalog and deploys `.pio/site`. It does not create a GitHub release.

After deployment, run `python tools/site.py --verify-published --require-bininstaller` from the same revision with a local site build. It verifies BinInstaller, all 60 catalog downloads (54 firmware files and six desktop downloads), the three package catalogs, every package and all 14 web installer manifests, image headers and SHA-256 values. CI and local firmware builds can have different timestamps.

Edit the guides in Markdown. Keep section order and heading counts aligned between each guide and its translation in `docs/ru/` so that the ENG / RUS switch preserves section links. Test search in each language. The home page uses `docs/site/hero.html` and the 22-column block art in `docs/site/wordmark.txt`. The generator renders the characters on a fixed grid so the strokes join even when a browser lacks a suitable font. The site respects the system's reduced motion preference.

## Reporting a problem

Run the [hardware checklist](HARDWARE.md#first-hardware-test) before claiming physical compatibility. Include the board SKU, flash size, panel, wiring changes, firmware file and SHA-256, version, steps, expected and actual result, and a sanitized serial excerpt. For Studio include Windows version, profile, execution mode, virtual speed and sensor settings. Remove SSIDs, passwords, addresses, location, flash dumps and private network responses before sharing logs or screenshots.

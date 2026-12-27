# Testing and release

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

`tools/release.py` checks the image headers, checksums, partition bounds, binary contents and expected ELF symbols. Pass environment names for a partial check, e.g. `python tools/release.py arkos arkos_sticks3`. With no arguments it verifies the complete set and produces `dist/ArkOS-0.4.0.zip` and `dist/SHA256SUMS.txt`. Rebuild after code or configuration changes; a matching version string alone cannot establish freshness.

Installer host tests exercise the real package parser, HTTP response handler and selection logic with simulated NVS, a digest fixture, button input and HTTP responses. They cover broken files, offline recovery, shop pagination, mirror fallback, failed writes and the USB timeout. Confirm the public shop separately by comparing its catalog and all packages to `python tools/desks.py` output in `.pio/desktops/`.

The boot fixtures simulate a stalled check, button bounce and holds, timer wrap, invalid images, corrupt Lua, low resources, SafeMod, sensor setup, unknown IDs and failed writes. Check all button timings, the two I2C addresses, power behavior and the panel on physical hardware before relying on recovery in the field.

## Virtual boards

On Windows x64, build the [Studio dependencies](../emulator/README.md#build-from-source) first. Install Pillow for pixel comparison and captures. Use an interactive Windows session for GUI tests.

```powershell
python -m pip install Pillow==13.0.0
python emulator/build.py --fetch
python emulator/test_device.py -v
python emulator/test_preview.py --out .pio/screenshots/preview
python tools/test_boards.py
python tools/test_cyd.py emulator dist/ArkOS-Installer-ili9341.bin --safe --out .pio/screenshots/safe
python tools/test_panels.py
python emulator/test_studio.py --out .pio/screenshots/gui
```

- `test_device.py` compares the C/Python structures, fills the input queue, crosses the mouse timer wrap and checks that rejected images cannot overwrite saved virtual flash.
- `test_preview.py` switches among the MA profiles, uses both Stick buttons and a hold, opens the keyboard, simulates a Wi-Fi connection on S3 and returns to the classic selector. It must create no virtual flash.
- `test_boards.py` launches 13 classic ESP32 images in separate QEMU processes. It runs the full keyboard scenario on ILI9341 Aurora and MA, checks six variants with swipes and Settings, and verifies brightness on Minimal. The four Installer scenarios test Wi-Fi navigation, offline setup, the real SHA-256 check over UART, a rejected update and a fresh QEMU process using the same flash. To isolate the default Installer run `python tools/test_boards.py arkos`.
- `--safe` presses BOOT three times on Check and twice on ArkOS, then checks that the isolated view ignores Installer USB commands. The default Installer run also submits a busy loop and a syntax error and confirms the saved Aurora still starts.
- `test_panels.py` compares the startup banners, Installer screens, Home, page two, the return swipe and Settings across matching desktops. It masks time and date. Run the full board matrix first.
- `test_studio.py` drives the Tk GUI, verifies pixel transfer and touch timing, cancels a dragged key, saves a PNG, tests BOOT and reset, and loads the standalone Minimal application.

## Measuring responsiveness

Use `python tools/test_cyd.py emulator dist/ArkOS-Aurora-ili9341.bin --typing --noise 24` for an isolated test. The script types `qwertyui` slowly, clears it, then queues eight 42 ms contacts with 20 ms gaps. It compares the input-field pixels and checks masking by rendering different passwords of equal length. The simulated sensor adds independent noise to ADC samples.

| Interaction | Observed work in the 0.3.0 tests |
|---|---|
| Aurora page change | About 25,000 LCD pixel writes |
| MA page change | About 23,000 LCD pixel writes |
| Touch speaker volume step | About 20,000 LCD pixel writes |
| Stick home focus change | Two 75 × 24 button fills, plus text |
| Stick keyboard column change | Two 22 × 17 cell fills, plus text |

A 320 × 240 screen has 76,800 pixels. The swipe regression check requires fewer than 40,000 writes. The Stick test counts fill areas using host drivers. These figures describe drawing work. Wall time depends on host load, and neither virtual milliseconds nor fill counts predict physical frame rate. A guest watchdog reset occurred once during a heavily loaded run. Capture UART and repeat in isolation if a guest restarts.

## Package the Windows app

```powershell
python emulator/build.py --portable
python emulator/test_portable.py
python tools/verify_archives.py
```

The portable test extracts `dist/CYD-Studio-win64.zip` in a temporary directory, verifies 13 bundled firmware files, boots the actual EXE using isolated flash, compares the LCD with the reference image, clicks the gear and checks Settings and clean exit. Keep the GUI visible and the mouse free. The test briefly moves the cursor to the gear and restores its original position.

The last command checks both ZIPs for damaged entries, compares their sources and firmware against the working tree and writes `dist/ARCHIVES-SHA256.txt`. Run it after packaging both archives from the same revision. The firmware build uses [sdk_paths.py](../tools/sdk_paths.py) to keep the developer's home directory out of Arduino HAL diagnostic strings.

## Build the documentation

```sh
python -m pip install -r docs/site/requirements.txt
python tools/site.py
python -m http.server 8000 --bind 127.0.0.1 --directory .pio/site
```

Open `http://127.0.0.1:8000/`. The generator converts the repository Markdown to static HTML, checks local links and anchors, copies screenshots, builds the search index and generates Web Serial manifests for available Installer images. `python tools/site.py --require-firmware` requires all seven boards. On pushes to `main` the Pages workflow builds and checks those targets before deploying `.pio/site`. The firmware workflow covers the 13 standalone builds and host tests.

Edit the guides in Markdown. The home page uses `docs/site/hero.html` and the 22-column block art in `docs/site/wordmark.txt`. The generator renders the characters on a fixed grid so the strokes join even when a browser lacks a suitable font. The site respects the system's reduced motion preference.

## Reporting a problem

Run the [hardware checklist](HARDWARE.md#first-hardware-test) before claiming physical compatibility. Include the board SKU, flash size, panel, wiring changes, firmware file and SHA-256, version, steps, expected and actual result, and a sanitized serial excerpt. For Studio include Windows version, profile, execution mode, virtual speed and sensor settings. Remove SSIDs, passwords, addresses, location, flash dumps and private network responses before sharing logs or screenshots.

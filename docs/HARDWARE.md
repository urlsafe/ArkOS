# Hardware and flashing

> We recommend a microSD card of at least 512 MB for apps and other stored data.
>
> [Card setup and recovery](START.md)

**Early alpha.** These are build targets. Physical tests on each revision are still required. Read the board markings and schematic before choosing an [image](../README.md#choose-a-firmware-image). Match the SoC, flash size, display bus, controller, touch chip and pin assignments. A matching screen diagonal alone is insufficient.

## CYD and E32R28T

ESP32-2432S028R (CYD) and E32R28T use a classic ESP32, 4 MB flash and DIO at 40 MHz. Installer uses [dual4.csv](../include/dual4.csv), Aurora and MA use [desks4.csv](../include/desks4.csv), and Minimal uses `huge_app.csv`. The TFT is 320 × 240 in landscape. Select ILI9341 or ST7789 according to the actual panel. XPT2046 is a resistive controller on a separate GPIO bus.

| Function | ESP32 GPIO |
|---|---|
| SPI display | MOSI 13, MISO 12, SCLK 14, CS 15, DC 2, reset shared with board |
| Backlight / BOOT | 21 / 0 |
| XPT2046 | CS 33, CLK 25, MOSI 32, MISO 39, IRQ 36 |
| Speaker signal | DAC2 on 26. E32R28T also enables the amplifier by driving 4 low |
| External amplified analog mic | ADC1 on 35, if available and unused on this revision |

On a regular CYD, GPIO4 belongs to the RGB LED. DAC1 on GPIO25 conflicts with the touch clock. Use an amplifier or the board's amplified audio output. Never drive a low-impedance speaker directly from a DAC. A floating ADC pin can report noise even without a microphone.

The ST7789 color order is RGB for E32R28T and BGR for CYD. The initial landscape calibration for X / Y is `200…3700 / 240…3800` on CYD and `493…3398 / 706…3446` on E32R28T. To calibrate a unit, record stable raw values near each edge, check the axis direction and adjust `CAL_X_MIN/MAX` and `CAL_Y_MIN/MAX` in [Touch.h](../lib/ArkOS/src/internal/Touch.h). Landscape X comes from channel 0x90 and Y from 0xD0. Rebuild and recheck the four corners and center. The simulator's calibration controls change only the virtual sensor.

## ESP32-S3 with 16 MB flash

`arkos_s3_16mb`, `s3_16mb` and `ma_s3_16mb` target an ESP32-S3-DevKitC-1 with 16 MB flash, DIO at 80 MHz and **external SPI ILI9341 and XPT2046**. All three builds use [desks16.csv](../include/desks16.csv). PSRAM is optional. An integrated CYD S3 may use different pins, parallel RGB, an I/O expander or capacitive touch. Check its exact model and schematic before using this profile. A different bus or touch controller needs driver work.

| External device | ESP32-S3 GPIO |
|---|---|
| ILI9341 | MOSI 11, MISO 13, SCLK 12, CS 10, DC 9, RST 8 |
| Active-high backlight control | 21 |
| XPT2046 | T_CS 4, T_CLK 5, T_DIN 6, T_DO 7, T_IRQ 15 |
| MAX98357A I²S | BCLK 16, LRC/WS 17, DIN 18 |
| Analog mic with preamp | OUT to 1 (ADC1) |
| BOOT | 0 |

Disconnect power before wiring. Use a common ground and 3.3 V logic. Keep biased analog signals within 0–3.3 V. Use the display's control input or a suitable transistor for backlight power. Wire the speaker across the amplifier outputs and follow the amplifier's power and enable requirements. See [TFT setup](../include/User_Setup.h), [touch and backlight](../lib/ArkOS/src/internal/Cyd.h) and [audio](../lib/ArkOS/src/Audio.cpp).

## M5Stick with 8 MB flash

Installer and native MA use M5Unified and M5GFX in landscape at 240 × 135. Both use [desks8.csv](../include/desks8.csv). Their binaries are specific to the device. The name “Plus3” is ambiguous; check the printed SKU before using either profile.

| Function | [StickC Plus2 K016-P2](https://docs.m5stack.com/en/core/M5StickC%20PLUS2) | [StickS3 K150](https://docs.m5stack.com/en/core/StickS3) |
|---|---|---|
| Chip | ESP32-PICO-V3-02, 2 MB Quad PSRAM | ESP32-S3-PICO-1-N8R8, 8 MB Octal PSRAM |
| LCD MOSI/SCLK/DC/CS/RST/BL | 15/13/14/5/12/27 | 39/40/45/41/21/38 |
| A / B | 37 / 39 | 11 / 12 |
| Audio | Buzzer on 2, SPM1423 PDM clock 0, data 34 | ES8311, AW8737 and MEMS mic. MCLK 18, BCLK 17, WS 15, data 14/16, SCL 48, SDA 47 |
| Power | GPIO4 held high after startup; C on 35 | M5PM1. The firmware caps speaker gain at 190/255 |

For battery power on Plus2, hold C for over two seconds. For StickS3 download mode, connect USB and hold power until the green LED blinks, then release. Verify the board's power mode before supplying external power through EXT_5V or Grove.

## Optional I2C sensors

Connect a BMP280 or BME280 before reset. Use 3.3 V logic, common ground and pull-ups to 3.3 V. Reserve GPIO **27 SDA / 22 SCL** on CYD and E32R28T or **41 SDA / 42 SCL** on the external SPI S3 profile. Check pin availability on the exact board. Stick uses M5Unified's external I2C bus. Ensure external power is available; ArkOS leaves the M5 external power setting off. Disconnect incompatible devices from those pins.

After the SafeMod selection window the driver probes `0x76` and `0x77` at 100 kHz. It reads chip ID register `0xD0` and accepts `0x58` (BMP280) or `0x60` (BME280). It writes `0x27` to `ctrl_meas` and checks the readback for temperature and pressure at 1× oversampling in normal mode. Unknown IDs receive no configuration. `ark.info('sensor')` reports the last successful name. This release uses the internet for weather. The sensor setup does not change the forecast source. There is no hot-plug scan. Sensor wiring and operation still require hardware tests.

## microSD and experimental hardware

Use 3.3 V SPI logic and a common ground. Confirm the schematic and avoid pins reserved for PSRAM, LCD and USB. Set all four `ARKOS_SD_CS`, `ARKOS_SD_CLK`, `ARKOS_SD_MOSI`, `ARKOS_SD_MISO` for custom builds. Standard M5Stick builds have no assigned SD pins.

| GPIO | CS | CLK | MOSI | MISO |
|---|---:|---:|---:|---:|
| CYD / E32R28T | 5 | 18 | 23 | 19 |
| ESP32-S3 SPI / S3 A/B | 40 | 39 | 38 | 47 |
| ESP32 A/B | 13 | 14 | 4 | 34 |
| StickC Plus2 + adapter | 33 | 26 | 32 | 36 |
| Cardputer | 12 | 40 | 14 | 39 |
| T-Embed | 39 | 40 | 41 | 38 |
| Waveshare S3 LCD 1.47 | 38 | 36 | 35 | 37 |

**StickC Plus2 with external microSD:** choose `arkos_stickc_plus2_sd` only with a dedicated 3.3 V SPI reader. Use HAT pins G26 and G36 (G36/G25 pad, keep G25 high impedance), Grove G32/G33 and common ground. Never apply Grove 5 V to a bare card. This profile reserves Grove even if mounting fails. External I²C, GPS and IR receive are disabled. The onboard IR emitter remains available. The wiring is experimental. The standard `arkos_stickc_plus2` profile uses internal flash.

Experimental: original Cardputer (not ADV), original T-Embed, Waveshare 1.47 with external B on GPIO4, StickC Plus, and generic ST7789 boards with active-low A/B. See `include/Button_Setup.h`. Check pin conflicts before testing. Boot also reads device IDs for MPU6050/9250, LIS3DH, ADXL345, VL53L0X, MAX3010x and LSM6DS3. In Tools, GPS reads NMEA RMC, infrared counts edges or sends eight test pulses, SPI tests query nRF24L01/CC1101 and stop when microSD owns the bus.

The external microSD Plus2 profile uses **BLE UART instead of SPP** and **Arduino SD over SPI without DMA** to fit alongside M5Unified and Wi-Fi in ESP32 IRAM. It mounts FAT at the same `/sd` path without automatic formatting; other SD profiles use ESP-IDF SDSPI. Physical wiring and power tests are still required.

For other development boards, [boards.csv](boards.csv) lists **187 PlatformIO definitions**, not 187 tested devices. `tools/boards.py` creates an experimental Installer for an external **ST7789 135×240**, two active-low buttons, microSD and a shared I²C/GPS/IR connector. Built-in displays, cameras, keyboards, battery controllers and vendor pin maps are not automatically supported. Select the exact ID and assign every pin from its schematic; disconnect conflicting onboard peripherals. ESP32-C3/C6, ESP32-S2 and other architectures are excluded. The upstream ID `sparkfun_esp32s2_thing_plus_c` identifies the classic ESP32 Thing Plus C despite its name.

```sh
python tools/boards.py
python tools/boards.py --check
python tools/boards.py esp32dev --pins 23,18,21,19,22,25,32,33,27,26,13,14,4,34 --build -j 1
```

GPIO order: `MOSI,SCLK,CS,DC,RST,BL,A,B,AUX_RX,AUX_TX,SD_CS,SD_CLK,SD_MOSI,SD_MISO`. Optional final pins: `RADIO_CS,RADIO_CLK,RADIO_MOSI,RADIO_MISO` for a **separate** connector. The generator rejects duplicates, reserved flash/PSRAM/USB pins and input-only pins used as outputs. It cannot detect board-specific onboard connections, voltage levels or strap resistor conflicts. Check those before power-on. Generated `.ini`, `.h` and application `.bin` stay in `.pio/`. The board marker includes the pin-map hash. There is no automatic upload or public OTA feed; use the generated PlatformIO environment for first flashing and matching SYA! application updates. Standard BinInstaller images do not support a custom pin map.

## Flash layout

| Component | Classic ESP32 | ESP32-S3 |
|---|---|---|
| Full merged file write address | `0x0` | `0x0` |
| Bootloader inside file | `0x1000` | `0x0` |
| Partition table | `0x8000` | `0x8000` |
| Initial OTA data (`boot_app0.bin`) | `0xe000` | `0xe000` |
| First application | `0x10000` | `0x10000` |

4 MB CYD Installer uses `dual4.csv`: two `0x1d0000` app slots at `0x10000` and `0x1e0000`. Classic standalone CYD, StickC Plus and ESP32 A/B builds have one slot. 8 and 16 MB targets use pairs of `0x330000` and `0x640000` slots respectively.

## Back up and flash

Back up the entire flash and microSD separately. The 128 KiB `desks` NVS partition starts at `0x3b0000` on dual-slot 4 MB CYD Installer, `0x310000` on older single-slot 4 MB layouts, `0x670000` on 8 MB and `0xc90000` on 16 MB. Never erase a region using offsets from another layout. A layout change requires the full image. Keep your packages before switching.

Use a reliable USB data cable. Close serial monitors before flashing. These commands use esptool 4.x in a separate Python environment. Substitute your port and the exact file. On Linux the port may be `/dev/ttyUSB0` or `/dev/ttyACM0`.

```sh
python -m pip install esptool==4.8.1
python -m esptool --port COM5 flash_id
python -m esptool --port COM5 read_flash 0 ALL board-backup.bin
```

Store the backup privately because it can contain settings and credentials. Compare the detected chip and flash size with the table. Verify the download against `dist/SHA256SUMS.txt`, for example with `Get-FileHash .\dist\ArkOS-MA-ili9341.bin -Algorithm SHA256` in PowerShell or `sha256sum -c SHA256SUMS.txt` inside `dist` on Linux.

Example for **classic ESP32 CYD with ILI9341**, using a full image:

```sh
python -m esptool --chip esp32 --port COM5 --baud 460800 write_flash 0x0 dist/ArkOS-Installer-ili9341.bin
```

For S3 use `--chip esp32s3` with its matching file. Reset after a successful verification. If the board cannot enter download mode, follow the vendor's BOOT/EN sequence and retry at 115200 baud. Leave secure boot or flash encryption configurations to the board's existing provisioning process. Do not erase a board just to resolve a display mismatch.

## First hardware test

| Wi-Fi | Time & weather | Appearance |
|:---:|:---:|:---:|
| ![Wi-Fi setup](screenshots/wifi.png) | ![Clock before network sync](screenshots/weather.png) | ![Theme, brightness and widgets](screenshots/appearance.png) |
| **Bluetooth** | **Speaker** | **Microphone** |
| ![Bluetooth controls](screenshots/bluetooth.png) | ![Speaker controls](screenshots/speaker.png) | ![Mic meter](screenshots/microphone.png) |

These reference screens come from a virtual CYD. Check the actual radios and audio paths on your board.

1. Open serial at 115200 (USB CDC on StickS3). Record the revision, environment, firmware checksum, version and desktop from `[ark]`. Check for unexpected resets and watch free heap.
2. Check orientation, color order, brightness and all four corners. Swipe down from the top and back up. Try Settings and BOOT. On Stick, test Alerts, clicks and holds for both buttons.
3. In Settings → Wi-Fi → Connect, choose a visible 2.4 GHz network. Verify that the password field opens immediately. Test masking, IP and gateway ping. Use **Hidden** to test manual SSID entry with `qwertyui` and the delete key. Confirm local time and weather. Time needs UDP 123; weather needs DNS and HTTPS. [Install Calculator](APPS.md) and verify offline launch after a restart.
4. Use a matching SPP or BLE UART client. Subscribe to BLE TX, test **Send hello**, disconnect and restart the server.
5. Start with low audio volume. Test the speaker, start the mic meter and compare silence with speech. Leave the screen and test the speaker again. If reporting problems, use the [test checklist](TESTING.md#reporting-a-problem).

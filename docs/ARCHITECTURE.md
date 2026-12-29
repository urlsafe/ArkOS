# Project structure and implementation

> We recommend a microSD card of at least 512 MB for apps and other stored data.
>
> [Card setup and recovery](START.md)

The default image links the ArkOS kernel, Installer, the Lua interpreter, shared apps and optional modules. The kernel owns devices and service lifetimes, so leaving a screen can keep a Wi-Fi connection alive. A downloaded [.adesk shell](INSTALLER.md) runs the desktop: it draws every Home pixel and defines navigation, state, timers and input handling. Native C++ modules have full hardware privileges. Only compile code you trust.

## Source tree

| Path | Responsibility |
|---|---|
| [platformio.ini](../platformio.ini) | Board, dependencies, flash layout, build flags and desktop source filter |
| [include/User_Setup.h](../include/User_Setup.h) | TFT_eSPI controller selection, color order, pins, SPI speed and fonts |
| [src/main.cpp](../src/main.cpp) | Arduino entry points, module registration and desktop factory call |
| [src/modules](../src/modules) | Optional observers. `StatusLog` reports heap and service transitions over serial |
| [lib/ArkOS/src](../lib/ArkOS/src) | `ArkOS.h`, `Kernel.cpp` and the five service implementations |
| [internal](../lib/ArkOS/src/internal) | Board constants, XPT2046 transactions, filtering and gestures |
| [lib/ArkApps/src](../lib/ArkApps/src) | Shared Lua host, package validation, HTTPS, ArkStore, launcher, notifications, preferences and native views |
| [src/desktops](../src/desktops) | `Installer/` selects and saves shells. Standalone targets use `Aurora/`, `MA/` or `Minimal/` directly. |
| [lib/ArkLua](../lib/ArkLua) | Lua 5.4.8 core with 32-bit numbers and no standard libraries |
| [desktops](../desktops) | Portable Lua shells. Only MinimalAurora is embedded for recovery. |
| [apps](../apps) | Downloadable `.apa` source files, including Calculator |
| [emulator](../emulator) | Tk window, isolated workers, native CYD model, QEMU bindings and Windows MA builds |
| [tests/host](../tests/host) | Driver substitutes, assertions and deterministic C++ scenarios |
| [tools](../tools) | Image merging, verification, source selection, asset generation, tests and website build |
| [docs](../docs) | English and Russian guides, screenshots and website assets |
| [.github/workflows](../.github/workflows) | Firmware CI and GitHub Pages deployment |

PlatformIO writes generated objects and downloaded libraries to `.pio/`. The release tools use `dist/`. Neither directory belongs in a source commit. [tools/sources.py](../tools/sources.py) defines the files included in both archives.

## From reset to Home

1. The ROM loads the bootloader. The bootloader reads the partition table and transfers control to the selected application. The [flash map](HARDWARE.md#flash-layout) differs by chip.
2. Arduino calls `setup()`. It attaches `StatusLog` and calls `Ark::os.begin(Desk::startup(Ark::desktop()), true)` for package hosts. The independent Minimal example passes its desktop directly. Installer links native app views from `SystemApps.cpp` or `MA/Stick.cpp`. On touch builds the Lua host can reuse two of Aurora's smooth fonts.
3. [Kernel.cpp](../lib/ArkOS/src/Kernel.cpp) sets up M5Unified on Stick, including the Plus2 power latch. Touch builds initialize LEDC, TFT_eSPI, landscape color order, XPT2046 and BOOT. The kernel opens serial at 115200 and turns on the backlight.
4. Arduino calls `Ark::os.loop()` repeatedly. [Boot.cpp](../lib/ArkOS/src/Boot.cpp) owns the loop until startup completes. [BootBoard.cpp](../lib/ArkOS/src/BootBoard.cpp) checks the board and delegates digest verification to a FreeRTOS task. Installer's `check()` parses the saved source without executing it. [SafeMod](INSTALLER.md#startup-and-safemod) stays in its own loop, monitoring memory, idle hooks and response time. Normal boot probes optional I2C sensors after the ArkOS banner.
5. The kernel initializes the clock and calls each registered module's `begin()` in registration order. [RunRun](../lib/ArkApps/src/RunRun.cpp) coordinates protection, settings, first boot and desktop selection. The runtime keeps the USB protocol available even when the desktop is disabled. See [SYA!](SYA.md) for the entry points and recovery rules.
6. [Installer](../src/desktops/Installer/Installer.cpp) shows its menu. If auto-start is enabled, after 1.6 seconds [Shell.cpp](../lib/ArkApps/src/Shell.cpp) creates a fresh Lua state, registers `ark`, loads the saved source in text mode and calls `draw()`.

## Application lifecycle

[Launcher.cpp](../lib/ArkApps/src/Launcher.cpp) implements the installed list, ArkStore, updates, removal and app execution. Installer and the launcher take turns using a single [Store](../lib/ArkApps/src/Store.h) buffer. Input cannot leave an active download until the HTTPS task releases it. A successful startup check precedes each record write. The active shell lives in `arkdesk/active`, and apps use `arkapps/app0` through `app5` in the same store. `arkui/look` in the selected store holds the theme, brightness step and widget flag. `Ark::Records` uses microSD on configured boards. Each record starts with a 32-byte HMAC over the path and content. Writes use `.tmp` and `.bak` files. The RAM fallback allows 24 entries and 24 KiB total.

Launching an [app](APPS.md) suspends the desktop interpreter. A separate Lua state receives only app capabilities. Closing the app frees that state, restores the desktop and requests a redraw. Standalone Aurora and MA use the same launcher from C++ and have no suspended Lua desktop. The Minimal example omits the package runtime.

## One loop iteration

```text
Wi-Fi poll → Wi-Fi state change → completed ping
           → weather poll → audio service → Bluetooth changes
           → minute change → buttons or touch
           → module ticks → desktop tick → delay(4)
```

At each event, the kernel calls `onEvent()` on every attached module, then on the desktop. The event is a stack object. Copy any data you need after the call. There is no event consumption flag. A module that draws over the desktop can leave stray pixels, so keep drawing in the view.

The delay yields to FreeRTOS. The actual period includes rendering and driver work. Use elapsed time in `tick()` for deadlines. A long synchronous redraw delays the next touch sample and the next audio buffer submission.

## Input and navigation

In Installer, Lua `event(kind,x,y)` decides what to do with a gesture. `ark.open()` requests a transition after the callback. System apps take over input and drawing, including password entry. When the app returns Home, the runtime calls `draw()` in the existing Lua state. Entering Installer destroys that state. Parsing, code execution and drawing are bounded; see [runtime limits](INSTALLER.md#runtime-limits).

[Touch.cpp](../lib/ArkOS/src/internal/Touch.cpp) checks PENIRQ, reads pressure, collects five coordinate pairs, sorts each axis and averages the middle three. It powers down the ADC and rechecks PENIRQ before accepting a position. A release during sampling discards that burst. The calibrated axes are mapped to landscape pixels and clamped.

`Down` captures the initial target. A matching `Tap` activates it. A drag ends with a swipe or `Cancel`; either clears pressed feedback. [TouchDesktop.cpp](../lib/ArkApps/src/TouchDesktop.cpp) owns the active screen and panel routing. [Radios.cpp](../lib/ArkApps/src/Radios.cpp) owns SSID and password editing. A horizontal drag cancels a key. A downward swipe from the first 28 rows opens [Notifications](../lib/ArkApps/src/SystemUI.cpp). Closing the overlay redraws the active screen without reinitializing an editor or app.

On Stick, M5Unified reports click and hold transitions. [Stick.cpp](../src/desktops/MA/Stick.cpp) maps these to focus movement, selection and back. Row and column selection reuse the same [character layouts](../lib/ArkApps/src/ArkKeyboard.h) as the touch keyboard.

## Rendering cost

A 320 × 240 RGB565 frame is 153,600 bytes. Even at 40 MHz SPI, sending that payload alone takes 30.72 ms. Commands, CPU work and bus gaps add to the cost. Drawing only changed regions helps both response time and memory use.

- [Aurora](../src/desktops/Aurora/Aurora.cpp) composes the splash gradient and glow in a 640-byte scanline. It decodes wallpaper runs for a requested rectangle and reuses the loaded font. The panel clock can refresh separately.
- [MA](../src/desktops/MA/MA.cpp) uses built-in fonts and rectangles. On Stick, a focus move redraws the previous and current control. Cursor movement within a keyboard row updates two cells.
- Shared apps repaint individual status cards or audio values. The microphone view checks its meter every 100 ms. Touch text input repaints the field and key feedback; a layout switch repaints changed keys.

Generated font and wallpaper headers are checked in. Regenerate them with [gen_fonts.py](../tools/gen_fonts.py) and [gen_wallpaper.py](../tools/gen_wallpaper.py) when changing the artwork. Keep large assets in the desktop directory so other desktops can omit them.

## Background work and ownership

| Service | Background work | Loop-side result |
|---|---|---|
| [Installer and ArkStore](../lib/ArkApps/src/Store.cpp) | A 12,288-byte task fetches a bounded catalog or package. An atomic completion flag transfers ownership. | Checks metadata and hash, runs the first Lua frame, then saves the source as a single record. |
| [Wi-Fi](../lib/ArkOS/src/Wifi.cpp) | Arduino station stack; ESP-IDF ICMP callback publishes an atomic completion | Polls association every 100 ms and dispatches `WifiChanged` or `PingFinished` |
| [Weather](../lib/ArkOS/src/Weather.cpp) | A single 12,288-byte FreeRTOS task runs HTTPS and parses bounded JSON | Consumes a completed result only for the current connection generation, updates the UTC offset and signals `WeatherChanged` |
| [Clock](../lib/ArkOS/src/Clock.cpp) | SNTP sets system time after association | Uses system time or build time plus uptime; formatting applies the offset |
| [Bluetooth](../lib/ArkOS/src/Bluetooth.cpp) | SPP buffer on ESP32; BLE RX callback on S3 enqueues bytes | Checks server and client state; consumers drain bytes in bounded batches |
| [Audio](../lib/ArkOS/src/Audio.cpp) | DAC tone generator, I²S DMA or M5Unified audio driver | Stops tones at their deadline, refills I²S without waiting and calculates peak-to-peak mic level |

Network callbacks never draw. A stale weather task can finish after disconnection; a generation check keeps it from replacing a newer result. Wi-Fi and Bluetooth persist across navigation. Leaving the mic screen stops monitoring, and closing the radio editor clears its buffers.

## Where to make a change

For a new appearance, follow [Create a desktop](DESKTOP.md). For a downloadable tool, [write an app](APPS.md#write-an-app). For a shared native settings view, add a `Screen` entry and matching title, route it through `show()` and `tap()`, and update Settings. The grid relies on the contiguous `Wifi`, `Bluetooth`, `Speaker`, `Mic` order. Add a button view in `Stick.cpp` if it belongs on Stick. Keep long-running device work in a service or module.

For a board variant, add a dedicated environment, review every pin and memory flag, then extend `tools/images.py`, `tools/release.py`, the CI matrix and [hardware guide](HARDWARE.md). A new controller or bus may need a new display or input driver. See [Testing](TESTING.md) for the checks to run.

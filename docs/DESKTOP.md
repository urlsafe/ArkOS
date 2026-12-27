# Create a native desktop

To write a portable Lua shell for ArkOS-Installer, start with the [.adesk guide](INSTALLER.md). This tutorial covers custom C++ behavior in a dedicated firmware build.

Build a small dashboard called Counter. It displays the time and counts taps or A presses. BOOT or a long A press resets the count. The same source works on touch boards and M5Stick. You can then reuse the bundled apps or attach an independent module.

## 1. Establish a baseline

Install Python 3.12 and PlatformIO Core. Run these commands in the project root, alongside [platformio.ini](../platformio.ini):

```sh
python -m pip install platformio==6.2.0
python tools/images.py -j 1 minimal
```

Open `dist/ArkOS-Minimal-ili9341.bin` in [CYD Studio](../emulator/README.md) with the classic ILI9341 profile. Confirm that tapping the screen toggles brightness. Read [Minimal.cpp](../src/desktops/Minimal/Minimal.cpp) to see the entire touch-only example. You can build without Studio or a connected board.

## 2. Add a desktop directory

Create `src/desktops/Counter/Counter.cpp`. Keep the capitalization exact for Linux CI. Include the public header. The kernel initializes the display before `begin()`, so this code can draw immediately.

```cpp
#include <ArkOS.h>

class Counter final : public Ark::Desktop {
    uint32_t count = 0;

    void line(int y, const char* text) {
        auto& lcd = Ark::os.display;
        lcd.fillRect(8, y, ARK_SCREEN_W - 16, 22, 0x0000);
#ifdef ARKOS_STICK
        lcd.setTextSize(2);
        lcd.setTextColor(0xffff);
        lcd.drawString(text, 10, y + 2);
#else
        lcd.setTextDatum(ML_DATUM);
        lcd.setTextColor(0xffff, 0x0000);
        lcd.drawString(text, 10, y + 11, 2);
#endif
    }

    void drawCount() {
        char text[24];
        snprintf(text, sizeof text, "Count: %lu", (unsigned long)count);
        line(50, text);
    }

    void drawClock() {
        char text[6];
        Ark::os.clock.timeStr(text, sizeof text);
        line(90, text);
    }

public:
    const char* name() const override { return "Counter"; }

    void begin() override {
        Ark::os.display.fillScreen(0x0000);
        line(10, "ArkOS / Counter");
        drawCount();
        drawClock();
    }

    void onEvent(const Ark::Event& e) override {
        using Ark::EventType;
        switch (e.type) {
            case EventType::Tap:
            case EventType::Select: ++count; drawCount(); break;
            case EventType::Home: count = 0; drawCount(); break;
            case EventType::Minute:
            case EventType::WeatherChanged: drawClock(); break;
            default: break;
        }
    }
};

Ark::Desktop& Ark::desktop() {
    static Counter instance;
    return instance;
}
```

The factory must return a reference that survives `setup()`. A function-local static meets that requirement. There must be one factory in the selected build. Leave [main.cpp](../src/main.cpp) in charge of `setup()` and `loop()`. This example erases only one line per change, including when the number shrinks. `WeatherChanged` covers a new UTC offset that can arrive between minute events.

## 3. Choose a board

Append the following sections to `platformio.ini`. An environment inherits the board's libraries, pin flags and partition scheme. `custom_desktop` selects the directory. The inherited `build_src_filter` already selects `main.cpp`, modules and that directory.

```ini
[env:counter_cyd]
extends = env:cyd_ili9341
custom_desktop = Counter

[env:counter_plus2]
extends = env:stickc_plus2
custom_desktop = Counter
```

For a different board, extend its [existing environment](../README.md#choose-a-firmware-image) and give the environment a new name. Use the board guard `ARKOS_STICK` for the display and input family. `CONFIG_IDF_TARGET_ESP32S3` identifies the chip; both a touch board and a Stick can use it.

```sh
python tools/images.py -j 1 counter_cyd counter_plus2
```

The CYD outputs are `dist/ArkOS-Counter-ili9341.bin` and `dist/ArkOS-Counter-ili9341-app.bin`. The Plus2 outputs end in `stickc-plus2.bin` and `stickc-plus2-app.bin`. A plain `python -m platformio run -e counter_cyd` also works and leaves the application in `.pio/build/counter_cyd/firmware.bin`.

## 4. Verify behavior

1. Load the full CYD image in Studio. Look for `[ark] ArkOS 0.4.0, desktop: Counter` in UART. Expect `Count: 0` and a time. The bundled MA preview is fixed to MA; use a physical Plus2 for the custom Stick firmware.
2. Tap twice. The number should become 2. Drag horizontally: this example ignores swipes, so the number should stay at 2.
3. Press BOOT, or hold A on Stick. The count returns to zero. The title should remain stable during updates. Check the next minute change.
4. After [checking the hardware](HARDWARE.md), upload with `python -m platformio run -e counter_cyd -t upload --upload-port COM5`. Substitute the actual environment and port. Open `python -m platformio device monitor -b 115200 -p COM5`.

For an experiment, keep these environments in a separate copy of the project. The official `tools/release.py` checks the bundled desktops and apps by symbol. Before distributing a new desktop, add matching checks there, add it to the CI matrix and make sure the output names are unique. When switching back, build the original environment again. There is no runtime desktop installer.

## 5. Reuse the touch apps

For a new touch theme that keeps Settings, the catalog, the keyboard and service views, derive from [Apps::TouchDesktop](../lib/ArkApps/src/TouchDesktop.h). The shortest working route is to copy `src/desktops/MA/MA.cpp` to `src/desktops/MyTheme/MyTheme.cpp`, rename class `MA` and its factory instance type to `MyTheme`, change `name()` and the top-right label, and set `custom_desktop = MyTheme` in a touch environment. Keep a single factory in that folder.

| Method | What your theme draws |
|---|---|
| `begin()` | Call `show(Screen::Home)` when ready. It sets screen state and draws the panel and content |
| `drawDesktop()` | The 320 × 204 area above the panel. Use `_page` to select the icon labels |
| `drawPanel()` | The bottom 36 rows. `title()` returns the current app name |
| `refreshClock()` | Time, date and weather regions on Home |
| `refreshPage()` | Optional optimized repaint of the icons and page indicator; defaults to `drawDesktop()` |
| `refreshPanelClock()` | Optional panel time update; defaults to `drawPanel()` |
| `pressIcon(index, pressed)` | Optional feedback on touch-down and cancellation |

Keep the shared hit regions aligned with your drawing:

- `x = 4…213`, `y = 10…89`: three 70-pixel cells. Page one opens Settings, Wi-Fi and Bluetooth. Page two opens Speaker, Microphone and Weather.
- `y = 170…203`: toggle page. The remaining area to the right of the icons or below them opens Weather.
- `y = 204…239`: `x < 45` toggles Apps, `x ≥ 278` toggles Settings and the middle returns home. The close button on app screens is at the top right.

If you override `onEvent()` or `tick()`, forward unhandled work to `Apps::TouchDesktop::onEvent(e)` or `Apps::TouchDesktop::tick(now)`. Otherwise the keyboard, navigation or microphone meter may stop responding. For a different layout and gesture policy, start from `Ark::Desktop` as in Counter. The Stick layout has its own [button implementation](../src/desktops/MA/Stick.cpp).

## 6. Add a module

Create `src/modules/HeapLog.h`. This example writes one diagnostic every ten seconds and returns immediately on other iterations. Unsigned subtraction handles the millisecond counter wrapping.

```cpp
#pragma once
#include <ArkOS.h>

class HeapLog final : public Ark::Module {
    uint32_t last = 0;
public:
    void tick(uint32_t now) override {
        if (uint32_t(now - last) < 10000) return;
        last = now;
        Serial.printf("[heap] %u bytes\n", (unsigned)Ark::os.freeHeap());
    }
};
```

In `src/main.cpp` include `"modules/HeapLog.h"`, declare `static HeapLog heapLog;` next to `statusLog`, and call `Ark::os.attach(heapLog);` inside `setup()` before `Ark::os.begin(...)`. Check the return value when attaching several modules. Registration accepts up to eight unique objects and closes at startup. For a real event observer see [StatusLog.h](../src/modules/StatusLog.h).

## Troubleshooting

| Symptom | Check |
|---|---|
| Undefined reference to `Ark::desktop()` | Directory case, inherited filter, preprocessor guards and factory namespace |
| Multiple definitions of `desktop()` | Two selected source files define the factory. Keep the one for your target |
| Missing `TFT_eSPI.h` on Stick | Use `Ark::os.display`, M5GFX methods and the Stick guard. Avoid including touch headers in a Stick build |
| Lag or missed taps | Remove waits and network calls from handlers, reduce the repainted area and measure LCD writes |
| Incorrect letters after dragging | Capture the intended key on `Down`, commit on `Tap`, clear feedback on `Cancel` and swipes |
| Time is off by hours | Check Wi-Fi, SNTP and weather status. Refresh on `WeatherChanged` as well as `Minute` |

Continue with the [API reference](API.md) and [test procedures](TESTING.md).

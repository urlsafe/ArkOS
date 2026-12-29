# ArkOS-Installer and Lua desktops

> We recommend a microSD card of at least 512 MB for apps and other stored data.
>
> [Card setup and recovery](START.md)

An `.adesk` is a complete Lua source file. The author writes the drawing code, decides how controls work and can implement features inside the shell. [Ember](../desktops/ember.adesk) has a stopwatch. [Terminal](../desktops/terminal.adesk) has a command palette with a live status page. [Aurora](../desktops/aurora.adesk) draws its own splash, icons, wallpaper, weather card and bottom panel. You can change all of these without compiling or flashing firmware.

The board runs the code locally. ArkOS owns the hardware, network services and system apps. The [native C++ guide](DESKTOP.md) covers adding drivers, new system capabilities and standalone firmware. Install only shells you trust: they can draw arbitrary interfaces and see input while they are active.

## Flash once

1. Identify the [board, panel and flash size](HARDWARE.md). Back up the board. Installer needs a dedicated partition, so use the full image for the first installation. The 16 MB S3 profile assumes external SPI ILI9341 and XPT2046 modules.
2. Close serial monitors and connect a data cable. Open [Install ArkOS](https://urlsafe.github.io/ArkOS/install.html) over HTTPS in desktop Chrome or Edge. Select your exact board, confirm the backup, choose **Connect & flash**, select the USB port and confirm installation in ESP Web Tools. Keep power connected until it finishes.
3. If the ROM does not respond, hold BOOT while tapping EN and release BOOT when connected. Use the [vendor procedure for Stick](HARDWARE.md#m5stick-with-8-mb-flash). Alternatively download the matching full Installer `.bin` and [flash it at 0x0](HARDWARE.md#back-up-and-flash). Never write a Lua file to a flash offset.
4. Close the dialog and restart. Wait for **Check**, the ArkOS logo and first-time setup. Look for **ArkOS-Installer** or `[installer] menu` at 115200 baud. Standalone images start their own UI after diagnostics and setup.

## Startup and SafeMod

All 26 firmware targets start with white Hobbes lettering on black. Use **BOOT** on a touch board or **A** on a Stick. Release between presses and keep successive presses within 750 ms. For early recovery, start pressing as soon as Check appears. ArkOS reserves the first 600 ms for input before accessing flash. Holding BOOT through reset can enter the ROM downloader.

1. **Check** (at least 1.2 s): ArkOS checks the CPU information, flash capacity, heap integrity, display geometry and Installer partition, verifies the running application with ESP-IDF and checks the stored source header and Lua syntax. No Lua statements run here. A blank desktop slot is normal. Press **three times** if verification stalls. This skips remaining preflight work, external sensor configuration and Installer auto-start for this boot. It leaves the saved file intact. A flash read already in progress can finish in the background.
2. **ArkOS** (1.5 s): press **twice** to enter **SafeMod**. Otherwise ArkOS checks the [optional sensor bus](HARDWARE.md#optional-i2c-sensors), starts the system services and registered modules, then runs [RunRun and ZsaSH](SYA.md#startup-and-recovery) on package hosts. First boot adds a three-second **hi** and **Setting Aurora** before the desktop or Installer menu.
3. **SafeMod** stays in a native read-only diagnostic view until reset. It shows the version and free memory. It never launches the saved shell, Installer, USB receiver, network services or optional drivers, and does not save files or migrate data (Check may already have mounted the card for reading). Reset to leave. To replace a bad shell, triple-press during Check on the next boot and select MinimalAurora.

| First boot · 3 seconds | Preparing the desktop |
|:---:|:---:|
| ![RunRun greeting](screenshots/hi.png) | ![Setting Aurora](screenshots/first-setup.png) |

| Screen / code | What to do |
|---|---|
| Ops / K01, K02 | Image verification failed or could not run. Back up the board and flash the matching full image. |
| Panic / 1 | Follow the hardware details on the screen or UART. Check board profile, flash, display and memory. |
| Desk Error / D01, D02 | Saved validation or runtime failure. Check the shell source, device requirements and serial log. Replace the desktop through Installer. |
| Warning | A shell exceeded a resource budget or failed after requesting a blocked file API. Review the reported reason. Bugs can trigger this heuristic. |
| Destroyed / S01 | SafeMod detected low free heap, repeated CPU starvation or a delayed loop. Reset into SafeMod, check power and reinstall trusted firmware if it recurs. This does not establish physical damage. |
| Setting up / Setting error M01, M02 | A sensor answered. The ID was unknown or setup failed. Check wiring and compatibility. Boot continues. |

At a kernel or hardware fault, press twice for SafeMod. Confirmed faults stop normal boot. At a runtime alert, tap, press BOOT or A, or wait eight seconds to return to Installer. The firmware can only display errors once the ROM, bootloader and display have started. It cannot recover a hard CPU lockup via a button sequence, test every physical peripheral, measure voltage spikes or count external SD card writes. Use a serial monitor if the display stays dark.

## Choose and switch desktops

| Aurora | MinimalAurora |
|:---:|:---:|
| ![Aurora in Installer](screenshots/lua-aurora.png) | ![MinimalAurora in Installer](screenshots/lua-minimalaurora.png) |
| **Ember** | **Terminal** |
| ![Ember stopwatch](screenshots/lua-ember.png) | ![Terminal command palette](screenshots/lua-terminal.png) |

- **EasyWave** is the first offline choice. [Using the carousel](START.md).
- **Aurora (Old)** in Desktop shop downloads the shell over Wi-Fi. Tap or press BOOT during the splash to skip it. On Stick press A.
- **MinimalAurora (Old)** runs the [offline recovery shell](../desktops/minimalaurora.adesk) embedded in the firmware. It opens immediately and skips animations. Both desktops support [ArkStore and .apa apps](APPS.md).
- **Desktop shop** lists the official and community shells. Use **Next page** to cycle through groups of three. Select a name to download, start and save it.
- **Wi-Fi setup** scans for 2.4 GHz networks. Pick a network to open its password field, enter the key and select **Join**. **Rescan** refreshes the list; **Hidden** opens manual entry. If an online install opened setup, it resumes on connection. Saved Wi-Fi credentials use AES-256-GCM; RAM mode skips saving. The clock and [weather services](API.md#clock-and-weather) start when connected.
- **Resume** reloads your active shell from the current store. ZsaSH can retain one previous version. Keep independent copies of your desktops.

| Choose a network | Enter its password |
|:---:|:---:|
| ![Network list on the offline CYD model](screenshots/setup.png) | ![Password keyboard](screenshots/network-key.png) |

These screenshots use CYD Studio's offline network. On a board, select your own access point.

On reboot a saved shell starts after 1.6 seconds, even offline. Tap during that interval or press B on Stick to stay in the menu. In a touch app, choose **Settings → Desktops**. From a touch shell press BOOT twice within 700 ms to get back even without a Settings shortcut. On Stick, B advances, holding B normally moves back and A selects. Hold A to leave a system app, then hold A on the desktop to return to Installer. A shell can customize short presses and swipes.

## Create a shell

Save the following as `bench.adesk` in a text editor. Tap the upper part of the screen or press A to count. Swipe or press B to reset. Tap the bottom band or hold B to open the Apps catalog. Returning from an app preserves the count.

```lua
-- ArkOS/2|bench|Bench|Your Name
local n = 0
local bg, ink = 0x0b1621, 0x77ffcc

local function count()
  ark.rect(12, 40, ark.w - 24, 38, bg)
  ark.text(14, 46, 'Count '..n, ink, 3)
end

function draw()
  ark.clear(bg)
  ark.text(14, 12, 'Bench   '..ark.info('time'), 0xffffff, 2)
  count()
  ark.rect(0, ark.h - 36, ark.w, 36, ink)
  ark.text(14, ark.h - 26, ark.stick and 'Hold B: Apps' or 'Apps >', bg, 2)
end

function event(kind, x, y)
  if kind == 'previous' or (kind == 'tap' and y >= ark.h - 36) then
    ark.open('apps')
  elseif kind == 'select' or kind == 'tap' then
    n = n + 1
    count()
  elseif kind == 'next' or kind == 'left' or kind == 'right' then
    n = 0
    count()
  elseif kind == 'minute' then
    draw()
  elseif kind == 'home' then
    ark.open('installer')
  end
end
```

The first line is a Lua comment with four pipe-separated fields: `-- ArkOS/2|id|name|author`. Use UTF-8 without a BOM, LF line endings and no NUL bytes. Keep the whole file within 16,384 bytes. The ID matches the filename without `.adesk`: 1–24 lowercase letters, digits or hyphens, starting with a letter or digit. Name (1–16 characters) and author (1–24) accept ASCII letters, numbers, spaces, dots, underscores and hyphens. Avoid surrounding spaces and leading hyphens. The prototype JSON layout format and precompiled bytecode are unsupported.

Run `python tools/desks.py bench.adesk` to check metadata, size and SHA-256. To compile and run your code with the same Lua interpreter as the device, install GCC and G++, then run these commands from the source root:

```sh
python tools/test_host.py
.pio/host/installer-touch bench.adesk
.pio/host/installer-stick bench.adesk
```

On Windows use `.pio\host\installer-touch.exe` and `.pio\host\installer-stick.exe`. The two executables run the first frame and five 100 ms steps with simulated drivers. Test gestures and app transitions separately. The board's UART reports `[shell]` errors with source lines where available.

## Lua lifecycle and drawing API

Write ordinary Lua 5.4 code: functions, locals, tables, closures, arithmetic, loops and conditionals. The only initial global API is `ark`. Use integer division `//` for pixel math and `..` to join strings and numbers. Standard libraries and base helpers such as `pairs`, `print`, `require`, `load` and `math` are absent. Use `for i=1,#items do ... end` to visit an array. Integers and floats are 32-bit.

| Callback | When ArkOS calls it |
|---|---|
| `draw()` | Required. Once after loading the file and again after leaving a system app. Reconstruct the screen from your state. |
| `event(kind, x, y)` | Required. Receives one event at a time. Decide what to redraw. Return quickly so the kernel can poll input and audio. |
| `tick()` | Required if you use `ark.after(ms)`. Called once at or after the deadline. Schedule again to animate. |

Touch events: `down`, `tap`, `cancel`, `left`, `right`, `swipedown`, `swipeup`, `home` (BOOT). Swipe coordinates refer to the initial contact. A downward swipe starting in the first 28 rows opens Notifications and sends `cancel` to the underlying view. Capture the pressed target on `down` for precise keys, activate on `tap` and cancel on a drag. Stick events: `select` (A), `next` (B), `previous` (hold B). Holding A on Home is reserved for Installer. Both platforms send `minute`, `wifi`, `bluetooth`, `ping` and `weather` changes. Read fresh values inside the handler.

| API | Behavior |
|---|---|
| `ark.w`, `ark.h`, `ark.stick` | 320 × 240 on touch, 240 × 135 on Stick. `ark.stick` is a boolean. |
| `ark.clear(rgb)` | Fill the display. Colors are integers `0xRRGGBB`, converted to RGB565. |
| `ark.rect(x,y,w,h,rgb[,radius])` | Filled rectangle, optionally rounded. Radius is at most half the shorter side. |
| `ark.circle(x,y,radius,rgb)` | Filled circle, centered at `x,y`. |
| `ark.line(x1,y1,x2,y2,rgb)` | Single-pixel line between two points. |
| `ark.text(x,y,value,rgb[,scale])` | Top-left aligned, transparent background, 6 × 8 cells at scale 1. Scales 1–4. Up to 96 bytes of printable ASCII and Russian UTF-8. Labels clip on the right. Erase the old area before writing a shorter label. |
| `ark.language()` / `ark.info('language')` | Returns `en` or `ru` for both desktops and apps. Read it in `draw()` after returning from Settings. For older hosts use `local ru = ark.language and ark.language() == 'ru'`. Lua `#` counts bytes. Keep package headers and command IDs in ASCII. |
| `ark.info(key)` | `time`, `date`, `weather` return strings. `sensor` returns the last configured module name or `None`. `uptime` (seconds), `heap` (free bytes) and `volume` (percent) return integers. `wifi`, `bluetooth` and `synced` report connection, enabled radio and clock sync as booleans. |
| `ark.info(key)` for appearance | `theme` is 0 (Aurora), 1 (Midnight) or 2 (Ember). `widgets` is a boolean; `brightness` is 20–100 in percent. Read them again in `draw()`. |
| `ark.smooth(x,y,value,fg,bg[,large])` | Optional on touch Installer. Up to 32 characters (64 bytes). Labels with Cyrillic use the bitmap font. Test `if ark.smooth then` and fall back to `ark.text` on other hosts. An optional final background color on rounded rectangles and circles also enables smoothing here. |
| `ark.open(id)` | Desktop only. Request `apps`, `arkstore`, `notifications`, `settings`, `wifi`, `bluetooth`, `speaker`, `mic`, `weather`, `about` or `installer` from an event or timer. The last request runs after the callback returns. |
| `ark.app(i)` / `ark.launch(i)` | Desktop only. Read an installed name by index (1–6) or `nil` for an empty position. Launch an existing index from an event or timer. Rebuild shortcuts from the current list on each `draw()`. |
| `ark.after(ms)` | Replace the shell's one pending timer. Use 1–60,000 ms (minimum actual delay 16 ms), or zero to cancel. Timers pause while system apps own the screen; overdue work runs on return. |
| `ark.trace(label)` | Print a short `[ui]` marker at 115200 baud. Use up to 40 ASCII letters, digits, spaces, dots, hyphens or underscores. |

Coordinates are integer pixels from `(0,0)` at the top left. Keep shapes entirely inside the display. Lua locals survive visits to system apps. Leaving for Installer or restarting destroys that state. The source file persists. For example, Ember saves a start timestamp in a local and calculates elapsed time from `ark.info('uptime')` after returning from Speaker.

## Runtime limits

[Shell.cpp](../lib/ArkApps/src/Shell.cpp) creates a separate Lua state with a 56 KiB allocation limit. Loading, parsing and live objects share the budget. Each protected callback has an instruction hook at roughly 60,000 Lua instructions, 512 drawing or trace calls and a drawing budget equivalent to five screens. A trace costs half a screen. The first callback includes file initialization and `draw()`. Large code or data can exhaust memory before the file size limit. Draw small changed regions. Use timers instead of a busy loop.

The runtime has no raw filesystem, HTTP, GPIO, native module loader, debug library or access to Wi-Fi credentials. System apps own credential input. These limits help recovery; this early alpha has no process isolation. A shell can imitate another screen. Only enter credentials in the trusted Installer or native Wi-Fi view. Review code before installing it.

## Send a local file

Open the device's Installer **main menu**, close other serial clients and use [Send a desktop over USB](https://urlsafe.github.io/ArkOS/shop.html#transfer). Choose the file, click **Connect & send** and select the board. Some USB bridges restart on open. Stay in Installer if needed. Avoid connecting to untrusted hosts while this menu is open.

The Web Serial client opens at 115200 baud. Each ASCII command ends with LF. Send `ARK:BEGIN`, wait for `ARK:READY`, then send `ARK:DATA:` followed by up to 64 bytes as lowercase hex and wait for `ARK:ACK` per chunk. Finish with `ARK:END:` and the 64-character lowercase SHA-256 of the original bytes. `ARK:SAVED` confirms startup and storage. `ARK:ERROR` indicates rejection. A 10-second pause cancels the transfer. After a timeout start again from the beginning.

## Storage and recovery

[Store.cpp](../lib/ArkApps/src/Store.cpp) uses fixed HTTPS origins, the ESP-IDF certificate bundle and no redirects. [Package.cpp](../lib/ArkApps/src/Package.cpp) parses the catalog and header. Installer checks ID, name, author, size and SHA-256 against the catalog. HTTPS and the publishing account protect the index. There are no independent author signatures. A USB hash verifies the transfer only.

After verifying a candidate in RAM, Installer compiles it, runs its top-level code and calls `draw()` before writing the original source to `arkdesk/active` in the selected store. An invalid transfer, syntax error or failed first draw leaves the previous shell available through **Resume**. Errors in later events or timers stop the shell. ZsaSH attempts to restore the previous version before returning to Installer. Choose **Resume** or install MinimalAurora offline. For headless recovery see [SYA!](SYA.md).

If an online install fails, check DNS, HTTPS and NTP (UDP 123). Wait for weather sync to finish. The board tries Supabase Storage first and falls back to GitHub Pages on transport or HTTP errors. The web shop uses the catalog on GitHub Pages first. Reload the catalog after an integrity error. Wi-Fi emulation in CYD Studio is limited; use offline setup or the automated UART scenario there.

## Publish a desktop

1. Add `<id>.adesk` under [desktops/](../desktops). Choose a unique ID. Credit the author and use code you have permission to distribute under the project license.
2. Run `python tools/desks.py` and `python tools/test_host.py`. Check app access, navigation, startup, a cold boot and both screen sizes. The catalog holds 16 entries and 4,096 bytes including both official defaults. Include screenshots and test details in a [pull request](https://github.com/urlsafe/ArkOS/pulls).
3. A maintainer reviews the code, behavior and resource use. GitHub Pages publishes the mirror after merge. Public users can read the shop. A submission grants no storage privileges.
4. Maintainers: use the public Supabase Storage bucket `arkos-desktops`, path `v3/`, 16,384-byte object limit, `text/plain` and `application/json` MIME types, and no anonymous write policies. On a trusted workstation provide a server-side project key via `ARKOS_STORAGE_KEY` and run `python tools/desks.py --publish`. Add `--configure-bucket` once to update the file size and MIME limits on the existing public bucket. The tool uploads reviewed files first, uploads `catalog.json` last and verifies the public bytes. Never put keys in firmware, a website, PR or commit. For a private fork change the URLs in [desks.py](../tools/desks.py) and `Store.cpp`, then rebuild firmware and site.

Keep `desktops/0.4.0/` unchanged: the site publishes it at `desktops/` for older devices. App-aware shells use `desktops/v3/`. The `-- ArkOS/2` header still describes the source format.

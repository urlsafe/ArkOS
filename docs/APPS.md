# ArkStore and Lua apps

> We recommend a microSD card of at least 512 MB for apps and other stored data.
>
> [Card setup and recovery](START.md)

An `.apa` (ArkPackageApps) file contains one Lua application. A desktop (`.adesk`) draws Home and opens apps. ArkStore installs apps; Desktop shop switches desktops. The two catalogs and their storage slots are separate. This guide covers 0.5.0-dev. Devices on 0.4.0 need a firmware upgrade first.

ArkStore asks for confirmation before installing or updating. Check the author and digest prefix. SHA-256 can detect a changed transfer but cannot authenticate the publisher. Cancel is selected by default. An app can draw a fake prompt and observe input while active. Never enter credentials in third-party apps.

## Install and use Calculator

1. Start Aurora or MinimalAurora. In **Settings → Wi-Fi → Connect**, select a network, enter the password and press **Join**. Wait for network time. Use a blank password for an open network. For a hidden network choose **Hidden**, enter the name and press **Next**.
2. Open **ArkStore** from Home or **Apps**. Select **Calculator** once to download and install it. Wait for **Installed. Open from Home.** Choose **Home** or press BOOT. On Stick hold A.
3. Tap **Calculator** beside ArkStore. On Stick, cycle with B, move backward with a long B press and select with A. Use the same controls for calculator keys. Test `2 + 3 =` and `1 / 6 =`. Expect `5` and `0.166667`.
4. On touch screens, swipe down from the top edge for notifications and back up to resume. Close Calculator with **×**, BOOT or a long A press. Launch it again without Wi-Fi to check offline storage.

| Aurora with Calculator installed | Calculator after `2 + 3 =` |
|:---:|:---:|
| ![Home with Calculator](screenshots/installed.png) | ![Calculator running in a virtual ESP32](screenshots/calculator.png) |

[Calculator](../apps/calculator.apa) evaluates operations from left to right. **C** clears everything, **Del** undoes an input digit or point, **+/−** changes the sign and **%** divides by 100. Input accepts nine digits including at most six after the decimal point. Calculations use decimal groups with six fractional places. Division by zero and results outside nine whole digits show **Error**. Enter a new number to continue.

For local testing, download [calculator.apa](https://urlsafe.github.io/ArkOS/apps/calculator.apa) and compare its SHA-256 with the [published catalog](https://urlsafe.github.io/ArkOS/apps/catalog.json). To install on a board, select the app in ArkStore.

## Manage installed apps

Touch Home shows ArkStore and the first two apps in slot order. **Apps** lists every installed app. Use **Next page** to cycle through groups of three. Select a name for **Open**, **Remove…** or **Back**. Deletion needs **Confirm removal**. To update an app, choose it in ArkStore again. An update uses the existing slot for that ID.

Installer and standalone Aurora and MA share six slots (`arkapps/app0` through `app5`) in the 128 KiB `desks` partition. Changing the active desktop leaves the apps in place. The example Minimal firmware has no app runtime. Back up the board before changing its partition layout. A shell saved by 0.4.0 may lack the new shortcuts; choose MinimalAurora or reinstall Aurora from the new Installer menu.

You can also install a local `.apa` over USB with [SYA!](SYA.md). With ZsaSH active, updating an existing app reserves space for the previous package. If a new version fails in an event or timer, open the app again to use the restored version. Removing an app removes its backup.

## Write an app

Save this UTF-8 file as `counter.apa` with LF endings, no BOM and no NUL bytes. Tap anywhere except **Close** to count. On Stick press A to count and hold A to exit.

```lua
-- ArkApp/1|counter|Counter|Your Name
local count = 0
function draw()
  ark.clear(0x101820)
  ark.text(10, 8, 'Counter', 0x72fadc, 2)
  ark.text(10, 48, count, 0xffffff, 3)
  if not ark.stick then ark.text(ark.w - 68, 8, 'Close', 0xffffff, 2) end
end
function event(kind, x, y)
  if kind == 'tap' and x >= ark.w - 76 and y < 36 then
    ark.close()
  elseif kind == 'tap' or kind == 'select' then
    count = count + 1
    draw()
  end
end
```

The complete file must fit in 8,192 bytes. The first line is `-- ArkApp/1|id|name|author`. The ID must match the filename stem: 1–24 lowercase ASCII letters, digits or hyphens, starting with a letter or digit. The name (1–16) and author (1–24) allow ASCII letters, digits, spaces, dots, hyphens and underscores. Avoid leading hyphens and surrounding spaces.

`draw()` and `event(kind,x,y)` are required. Keep state in locals and make `draw()` reconstruct the screen after notifications. The [drawing, status, input and timer API](INSTALLER.md#lua-lifecycle-and-drawing-api) is shared with desktops. Use `ark.close()` from an event or timer to return. BOOT and long A are handled by the launcher. Apps have no `ark.open`, `ark.app` or `ark.launch`. They cannot read Wi-Fi credentials, write files or make network requests. The host exposes no Lua standard libraries. Each session starts in a new interpreter, with 32-bit integers and floats and the same [resource limits](INSTALLER.md#runtime-limits) as a shell. Closing discards the session. The paused desktop retains its own variables and timer.

## Test and publish

```sh
python tools/desks.py counter.apa
python tools/test_host.py
.pio/host/installer-touch counter.apa
.pio/host/installer-stick counter.apa
```

On Windows append `.exe` to the two executable names. These checks validate the header, compile the source and run the first frame and five 100 ms steps. Exercise input separately. For an offline installation demo in the development version of [CYD Studio](../emulator/README.md), select the S3 **MA · UI** profile, connect to a fictitious network and install the bundled Calculator. The preview resets when its worker exits.

Submit reviewed source under [apps/](../apps) with screenshots and test results for both displays. Run `python tools/desks.py` to generate `.pio/apps/catalog.json` and copy the packages. `python tools/site.py` puts the same files in `.pio/site/apps/` for GitHub Pages. The catalog holds up to 16 unique IDs within 4,096 bytes. The USB desktop sender accepts `.adesk` files only.

## Troubleshooting downloads

ArkStore fetches `https://urlsafe.github.io/ArkOS/apps/catalog.json` and then `<id>.apa` over HTTPS. The host checks the ID, name, author, byte count and SHA-256, runs the top level and first draw, then writes the original source. The publisher controls the catalog and files. Install only code you trust.

- **Check Wi-Fi and NTP:** confirm network access and UDP 123. While weather is loading, ArkStore waits for it to finish.
- **Download failed:** check DNS, HTTPS, the catalog URL and the deployed version. The development catalog must be published before a physical device can download the app.
- **Integrity check failed:** reload the catalog and retry. A line ending change alters the digest.
- **App failed its startup check / Application stopped:** inspect the `[shell]` diagnostic at 115200 baud and test the source with the host runner.
- **Remove an app first / Cannot save to flash:** free a slot or check the [partition layout](HARDWARE.md#flash-layout). Back up existing data before flashing.

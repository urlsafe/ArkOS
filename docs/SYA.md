# SYA! · SetYourArk!

> We recommend a microSD card of at least 512 MB for apps and other stored data.
>
> [Card setup and recovery](START.md)

**Experimental Windows x64 USB manager · ArkOS 0.5.0-dev · Early alpha · In development**

[Download the installer](https://urlsafe.github.io/ArkOS/SYA-Setup-win64.exe) · [SHA-256](https://urlsafe.github.io/ArkOS/SYA-SHA256.txt) · [Install ArkOS](https://urlsafe.github.io/ArkOS/install.html)

SYA! manages a physical ArkOS device, including one with no working desktop. It supports Installer, standalone Aurora and MinimalAurora in this development build. The educational Minimal image and 0.4.0 have no SYA! service.

![SYA! device tree and terminal showing help with simulated COM5 data](screenshots/sya.png)

*Example session with simulated device data. The port and available modules depend on the connected board.*

## Connect a board

1. Check the download with `Get-FileHash .\SYA-Setup-win64.exe -Algorithm SHA256`. The experimental installer is unsigned. It installs for the current Windows user and adds a Start menu shortcut. Remove it from **Settings → Apps**.
2. Close Web Serial, PlatformIO Monitor and other serial tools. Connect the board with a data cable. If Windows shows no COM port, check the board's USB bridge driver.
3. Start **SYA! - SetYourArk!**. **Auto** listens on USB serial ports at 115200 baud for an ArkOS announcement. Some bridges reset when opened. If SYA! sees ArkOS starting, it keeps the port open through setup. Press BOOT or A on **No Desk selected**. Choose a specific port if several boards are connected. Keep unrelated serial equipment disconnected while scanning.
4. Check the board, image and version in **Device structure**. Select a row to read its full value below the terminal. **Refresh** and `status` leave the desktop running. Close any app and let downloads finish before making changes.

The first change pauses the desktop. Use **Restart ArkOS** to return to it. This restarts the board only. The USB connection grants management access to the attached computer. Use a trusted host and trusted packages. A transfer checksum detects damaged data; it cannot establish who published it.

## Install and replace functions

Use **Install package** to select an [app](APPS.md) up to 8 KiB or a [desktop](INSTALLER.md) up to 16 KiB. Only Installer accepts `.adesk`. SYA! checks the transfer offset after each chunk and sends the SHA-256 of the original bytes. ArkOS checks the package and runs the first frame before saving. The tree shows `arkdesk/active`, installed `arkapps` slots, sizes and backup sizes. It hides Wi-Fi credentials and unrelated flash contents.

Select a module and click **Enable**, **Disable** or **Replace…**. A replacement opens the selected `.apa` when you choose the corresponding function in Settings or from a Lua desktop. The app runs in its own restricted interpreter. You can disable the native service separately. Missing apps fall back to the native entry if enabled. Changing a device driver, Init or the protection implementation requires a C++ build.

For example, install [Calculator](https://urlsafe.github.io/ArkOS/apps/calculator.apa), then type these commands at `user$ark-os -`:

```text
tree
route weather calculator
set weather off
reboot
```

After boot, open **Settings → Time & weather** to launch Calculator. Automatic network time still works. Restore the usual behavior with `route weather @native`, `set weather on` and `reboot`.

| Terminal input | Result |
|---|---|
| `help`, `clear`, ↑ / ↓ | Show commands, clear the console, recall input |
| `tree`, `status` | Refresh the structure or show heap, radios and volume |
| `manage`, `check` | Pause the desktop or ask the selected protection provider to inspect packages |
| `install C:\Ark\my app.apa` | Send a local file, including a path with spaces |
| `set wifi off`, `set bluetooth on` | Enable or disable a service. Other names: `speaker`, `mic`, `weather` |
| `route mic recorder`, `route mic @native` | Select an installed app ID or restore the native entry |
| `rollback calculator`, `rollback @desktop` | Restore the available previous package and consume its backup |
| `remove calculator` | Remove the app and its backup |
| `set guard off`, `set guard on` | Disable package protection or restore ZsaSH |
| `set init runrun`, `set init custom`, `set guard custom` | Select a built-in or compiled provider |
| `set desktop off`, `set desktop on` | Disable or resume the desktop on the next boot |
| `volume 30`, `beep` | Set the current volume or test the speaker |
| `reboot` | Restart the connected ArkOS board |

## Use ArkOS without a desktop

Run `set desktop off`, then `reboot`. The desktop remains in the current store. A lost or invalid selected desktop with no usable backup also leads to **No Desk selected**. A new, empty Installer offers its normal installation menu.

Press **BOOT** or Stick **A** to search for SYA!. A successful handshake shows a confirmation for three seconds. The display then turns black and only the USB manager handles commands. If the search takes more than 12 seconds or the heartbeat stops for 10 seconds, ArkOS displays a connection error and listens again. Check the cable, port and other serial clients. Wait for the black screen before writing.

To return, install a working `.adesk` if needed, use `set desktop on` and restart ArkOS. If USB management is unavailable, press BOOT or A three times during Check to skip automatic startup and reach Installer. [SafeMod](INSTALLER.md#startup-and-safemod) runs read-only diagnostics and has no USB manager.

## Startup and recovery

After hardware diagnostics, ZsaSH inspects the package store. RunRun reads the device configuration and initializes the desktop. On first use it displays **hi** for three seconds, then **Setting Aurora**, applies display preferences, indexes apps and records completion. A missing completion record repeats setup. Selecting online Aurora still requires Wi-Fi. MinimalAurora works offline.

- **Init error:** an invalid selector, missing provider, startup failure or 30-second timeout stops startup. Press BOOT or A to switch a faulty custom Init back to RunRun, or continue past a failed built-in setup. A custom hook must return control for timeout handling to work.
- **ZsaSH error:** a damaged provider selection or failed storage inspection raises a warning. BOOT or A continues without protection for this boot. Use `set guard on` to restore the built-in selection. Disabling protection removes backup and rollback support; package checks and Lua resource limits remain active.
- **Damaged data:** module settings carry a checksum and a previous copy. ZsaSH checks package headers and Lua syntax, saves a previous valid file before an update and attempts to restore it on damage or a runtime failure. Reopen the restored app or choose **Resume**. The 128 KiB partition may fill before every slot has a backup. A failed backup write stops the update. Keep your own copies: overwritten, deleted or unrecoverable files can require reinstallation.

## Supply a custom Init

Implement [Desk::Init](../lib/ArkApps/src/RunRun.h) and pass a long-lived object to `startup` in [main.cpp](../src/main.cpp). A fresh configuration uses the supplied Init. An explicit saved choice takes precedence. Keep hooks short and return `Waiting` while work is pending. The runtime starts the desktop after `Ready`.

```cpp
struct MyInit final : Desk::Init {
    void begin(Ark::Desktop& desktop) override {
        Serial.printf("Starting %s\n", desktop.name());
    }
    Desk::Progress poll(uint32_t) override {
        return Ark::os.freeHeap() >= 32768 ? Desk::Progress::Ready : Desk::Progress::Failed;
    }
};
static MyInit myInit;
// Inside setup(), in place of the usual os.begin call:
// Ark::os.begin(Desk::startup(Ark::desktop(), &myInit), true);
```

For custom protection, implement `inspect`, `save`, `restore` and `erase` from [Desk::Protection](../lib/ArkApps/src/ZsaSH.h). Pass its address as the third argument to `startup`, build and flash, then choose `set guard custom`. Use `nullptr` for the second argument to keep RunRun. Provider code is trusted native firmware. The `.apa` sandbox cannot change boot logic.

## Firmware updates

Back up the board first. **Update OS** accepts a matching `-app.bin` on boards reporting **A/B** with protection enabled: the 8 MB Stick targets and the 16 MB S3 profile with the supplied two-slot layout. Keep power and USB connected until the client confirms the transfer. Then restart ArkOS. A full merged image belongs in the [flashing guide](HARDWARE.md), never in this dialog.

ArkOS streams into the inactive slot, checks the board marker, digest and ESP image, then selects it for the next boot. With a rollback-enabled bootloader, a trial boot requires successful startup and an eight-second verification window. A failed check or a reset before confirmation can return to the previous valid image. This cannot repair a damaged bootloader, partition table or missing fallback. 4 MB CYD Installer supports dual-slot updates with dual4.csv. Single-slot builds support package recovery only. Physical power-loss and rollback tests are pending.

## Build the Windows client

Use CPython 3.12 x64 with Tk and NSIS 3 on Windows. Run these commands from the repository root:

```powershell
python -m pip install -r sya/requirements.txt
python sya/test_transport.py
python sya/sya.py --self-test
python sya/build.py
```

The build tests `dist/SetYourArk.exe` offline and produces `dist/SYA-Setup-win64.exe`. On a clean Windows test account, `python sya/test_setup.py` installs it in a temporary folder, checks the shortcut and app registration, runs the installed executable offline and verifies removal.

The [client](../sya/transport.py) listens for `SYA:BEACON ArkOS/1`, sends `SYA:hello` and uses LF-terminated commands. [The device](../lib/ArkApps/src/SYA.cpp) accepts at most 96 bytes per hex chunk and cancels idle transfers after nine seconds. Legacy `ARK:` transfers remain available from the Installer menu.

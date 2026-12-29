# First steps with EasyWave

**ArkOS 0.5.0-dev · Early alpha · In development**

> We recommend a microSD card of at least 512 MB for apps and other stored data.

## Prepare the card and board

1. Check the [model, panel and wiring](HARDWARE.md). Back up both the card and flash. To try the interface without a board, use either **EasyWave · UI** profile in [CYD Studio](../emulator/README.md).
2. Use a healthy card with a single FAT32 partition. Save your files before formatting it on a computer. ArkOS never formats the card. The 512 MB recommendation is advisory.
3. Insert the card with power disconnected. Use [BinInstaller](BININSTALLER.md) to flash the full **Installer** image. Keep the card inserted whenever the board has power.
4. Wait for **Check → ArkOS → hi → Setting Aurora**. Choose **EasyWave** offline. Check the bottom of **Settings → About ArkOS** or `/system/storage` in SYA! for `microSD`, `RAM` or `Flash`.

## Choose your language and an app

Swipe up or down to bring an icon into the center. Tap it to select. In system menus swipe right or tap the heading to return. On Stick, B advances and A selects. Hold B to go to the previous item or hold A to go back.

| Home | Settings | Password |
|:---:|:---:|:---:|
| ![EasyWave](screenshots/wave-home.png) | ![Settings](screenshots/wave-settings.png) | ![Password keyboard, Russian](screenshots/wave-keyboard.png) |

1. **Settings → Appearance → Language: ENG** switches the system and up-to-date bundled packages to Russian. Use **Настройки → Оформление → Язык: RUS** to switch back.
2. Open **Settings → Connect Wi-Fi → Connect Wi-Fi**. Select a 2.4 GHz network to open the password field directly. Leave it blank for open networks. On Stick select a row, then a key. Choose **Join**.
3. Choose **Calculator** in **ArkStore**. Check the name, author and SHA-256 prefix. Confirm only if you trust the code. Cancel is selected by default. Launch Calculator from Home or **Apps**.
4. Offline, use **Settings → Tools** to set local time and weather. After power loss the manual clock restarts from the saved value. Under **Power** you can set a screen timeout, turn off radios or sleep until reset.

## Storage and recovery

`ArkOS/<identifier>/` on the card holds apps, the installed desktop, ZsaSH backups, language, appearance, service preferences, screen timeout, manual clock and weather, and encrypted Wi-Fi networks. The firmware, bootloader, device keys and Init/guard policy stay on the board. HMAC-SHA256 detects record changes. Ordinary records are readable. Leave the files intact and use the menu or SYA! to install packages.

The first normal boot with a card imports accessible records from compatible internal partitions. Originals remain for recovery. A new blank card does not import the old packages again. Keep your `.apa` and `.adesk` sources when changing layouts: the previous partition may become inaccessible.

- **RAM**: the card could not be used. Changes expire at reset and passwords are not saved. Power down, check the filesystem and connections and try again. Failed card writes never switch to flash.
- **Flash**: profile without configured card pins (stock M5Stick builds), or a Studio virtual board. External readers require a build with verified SPI wiring.
- **Backup**: use a reader and select **microSD → Back up card** and the root of the card in BinInstaller. Keep this copy with the full flash backup in `backups`. If the keys are lost, use **Restore previous data** on the same board, then **microSD → Restore to blank card** with `microSD.json`. When only the card changes, restore just the files.

## Network, updates and help

RunRun tries the last saved network. ArkOS stores up to four networks with AES-256-GCM. Use **Tools → Saved Wi-Fi → Forget all** to remove them. The device requests NTP time when connected. Online weather uses GeoJS to estimate location from your public IP. Open-Meteo receives coordinates to two decimal places and sees your IP. Save manual weather before connecting to disable weather requests. [API reference](API.md).

Compatible dual-slot boards with protection enabled check GitHub Pages for updates after time synchronization. At **New Version!** choose **Later** or **Install via Wi-Fi**. Keep power connected. SHA-256 verifies integrity; it cannot establish authorship. For recovery press BOOT three times during Check to suppress auto-start, or twice at the ArkOS logo for SafeMod.

If you try ArkOS, please [send a hardware report in Issues](https://github.com/urlsafe/ArkOS/issues/new/choose). Include your board revision, display, firmware filename, storage mode and steps to reproduce. Remove passwords, addresses, backups and personal data.

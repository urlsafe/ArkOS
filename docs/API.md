# API reference

> We recommend a microSD card of at least 512 MB for apps and other stored data.
>
> [Card setup and recovery](START.md)

Include `<ArkOS.h>`. The public declarations are in [ArkOS.h](../lib/ArkOS/src/ArkOS.h). The singleton `Ark::os` owns the display and services. Call this API from the Arduino loop task. Background tasks should post results for the loop to consume. The [desktop tutorial](DESKTOP.md) shows a complete implementation.

## Kernel and modules

`Ark::russian()` reports the current UI language. `Ark::tr(english, russian)` selects a label. `Ark::setRussian(bool)` returns false if saving fails and leaves the current language unchanged. Use `Ark::Text::draw(text, x, y, color)` for mixed ASCII and Russian UTF-8, and `Ark::Text::columns(text)` for the visible width in cells.

| Member | Contract |
|---|---|
| `bool os.attach(Module&)` | Register before startup. Rejects duplicates, late calls and more than eight modules. The caller owns the object |
| `void os.begin(Desktop&, bool diagnostics = false)` | Initialize once. Firmware passes `true` to run [boot diagnostics](INSTALLER.md#startup-and-safemod) in `loop()` before starting modules and the desktop. The single-argument form starts services immediately for native previews and tests. |
| `void os.loop()` | Service devices, dispatch events, call ticks and yield. Call repeatedly from Arduino `loop()` |
| `os.display` | TFT_eSPI on 320 × 240 touch targets, M5GFX reference on 240 × 135 Stick. Use `ARK_SCREEN_W` and `ARK_SCREEN_H` |
| `os.setBrightness(uint8_t duty)` / `os.brightness()` | Set or read 0–255. At 0, input and services still run |
| `os.freeHeap()` / `os.uptimeMs()` | Available heap in bytes (`uint32_t`) and monotonic milliseconds since boot (`uint64_t`) |

`Ark::Module` offers optional `begin()`, `onEvent(const Ark::Event&)` and `tick(uint32_t nowMs)` hooks. `Ark::Desktop` additionally requires `const char* name() const` and an implementation of `begin()`. Define `Ark::Desktop& Ark::desktop()` once. `ARKOS_VERSION` is the firmware version string.

With diagnostics enabled, `Desktop::check()` runs before any module starts. Use this hook only for short, read-only validation. It defaults to `true`. Installer uses it to disable automatic launch after a bad saved header or syntax error. Native code can include `<Boot.h>` and read `Ark::Boot::skipped()` and `Ark::Boot::sensor()`.

## Events

`Event` contains `EventType type` and signed 16-bit `x`, `y` in landscape coordinates. Top left is `(0, 0)`. Only use coordinates for touch events. Events are dispatched synchronously to modules, then to the desktop. Read service state in the handler.

| `Ark::EventType` | Meaning |
|---|---|
| `Down` | First accepted position. Highlight the target |
| `Tap` | Released after 12–2000 ms, with movement no greater than 18 pixels on either axis |
| `SwipeLeft`, `SwipeRight` | Horizontal displacement at least 54 pixels and at least twice the vertical displacement, within 1000 ms |
| `SwipeDown`, `SwipeUp` | Vertical displacement at least 48 pixels and at least twice the horizontal displacement, within 1000 ms. All swipe events carry the initial coordinates. A downward swipe starting at `y < 28` opens Notifications in the supplied touch desktops. |
| `Cancel` | Other release, including a drag or long hold. Clear feedback without activating the target |
| `Home` | BOOT falling edge or Stick A hold |
| `Select`, `Next`, `Previous` | Stick A click, B click, B hold, respectively |
| `Minute` | UTC minute changed, including a jump following clock synchronization |
| `WifiChanged` | Station state changed |
| `PingFinished` | Accepted ICMP request reached a terminal state |
| `BluetoothChanged` | Enabled state or presence of a connected client changed |
| `WeatherChanged` | Weather state changed. Read the latest value and UTC offset again |

The touch driver ignores new contact for 10 ms after a release. The shared keyboard accepts all 95 printable ASCII characters. It commits the initial target to avoid finger drift. A swipe on a key cancels the selection.

## Wi-Fi and ping

`os.wifi.connect(ssid, password, timeoutMs)` starts an asynchronous 2.4 GHz station connection. Defaults: `password = nullptr`, `timeoutMs = 15000`. SSID length is 1–32 bytes and the password limit is 64 bytes. The network may impose stricter rules. A true result means the request started. Wait for `WifiChanged` and check `connected()` before using the IP address. Driver persistence is disabled. ArkOS saves up to four networks with AES-256-GCM after a successful connection. The key stays in NVS. RunRun calls `reconnect()` at boot. `forget()` removes all networks.

- `scan()` starts an asynchronous scan while disconnected. `WifiChanged` signals transitions to `Scanning`, `Scanned` or `ScanFailed`. Read `count()` and `network(i)` for up to 16 distinct visible SSIDs in driver order. Copy names before the next scan. An invalid index returns `nullptr`.
- Other `state()` values are `WifiState::Off`, `Connecting`, `Connected`, `Disconnected`, `Failed` and `TimedOut`. `disconnect()` also turns off the radio and requests cancellation of a pending ping.
- `ip()`, `gateway()`, `ssid()` and `rssi()` return connection details, or empty addresses, an empty string and zero when offline.
- `ping(IPAddress target, uint32_t timeoutMs = 1000)` accepts one unicast IPv4 echo request at a time, with timeout 1–10000 ms. For the gateway use `Ark::os.wifi.ping(Ark::os.wifi.gateway())`. Handle immediate rejection at the call site.
- `pingState()` returns `Idle`, `Pending`, `Reply`, `Timeout`, `Cancelled` or `Error` in `Ark::PingState`. Read `pingMs()` only for `Reply`. Some gateways ignore ICMP even when internet access works.

## Clock and weather

`os.clock.now()` is a 32-bit epoch in seconds, independent of the local offset. Until system time is plausible, it advances the compilation date and time using uptime. `synced()` tests whether system time is at least 2024-01-01. It does not measure NTP accuracy or freshness. `offsetSeconds()` is signed and starts at zero. `timeStr(buf, n)` formats `HH:MM` into at least 6 bytes; `dateStr(buf, n)` produces e.g. `Sun, 27 Dec` (use 16 bytes).

On connection, ArkOS requests UTC from `pool.ntp.org`, `time.cloudflare.com` and `time.google.com`. After synchronization it contacts [GeoJS](https://www.geojs.io/) for IP-derived coordinates and [Open-Meteo](https://open-meteo.com/) for current temperature, weather code and `timezone=auto`. These providers see the public IP address; Open-Meteo receives coordinates rounded to two decimal places. VPNs and mobile gateways can change the estimated location. The UTC offset is refreshed with the weather. The last value may be stale across a daylight-saving change or a move.

To skip the GeoJS lookup, add both build flags to a derived environment. Use public example coordinates for shared builds. Fixed coordinates are embedded in the firmware and still sent to Open-Meteo.

```ini
[env:ma_fixed_location]
extends = env:ma
build_flags =
    ${env:ma.build_flags}
    -DARKOS_LATITUDE=52.52
    -DARKOS_LONGITUDE=13.41
```

`os.weather.state()` returns `WeatherState::Offline`, `Syncing`, `Loading`, `Current` or `Failed`. `refresh()` schedules work when online and idle. The worker uses the ESP-IDF certificate bundle, rejects redirects, limits each body to 2047 bytes and uses a 7500 ms HTTP timeout. Time sync can wait 20 seconds. Normal refresh is every 30 minutes; errors retry after one minute.

`valid()` means at least one sample succeeded. Use `celsius()` and `conditions()` when valid, and `state()` to check freshness. `status()` describes the current operation. `summary(buf, n)` writes a display string with `Last:` for a cached sample or a status when no data exists. A 48-byte buffer is sufficient.

## Bluetooth serial

Call `os.bluetooth.start("ArkOS")` on demand. `transport()` identifies the backend. `enabled()` indicates the service is running; `connected()` indicates a client. `disconnect()` disconnects clients. `stop()` shuts down the service. ESP32 accepts a name up to 64 bytes; use 1–29 bytes for portability to S3.

| Chip | Client and transport |
|---|---|
| ESP32 (except the BLE profiles below) | Classic Bluetooth SPP terminal |
| CYD Installer / StickC Plus2 with microSD / generated custom builds | BLE UART peripheral |
| ESP32-S3 | BLE UART peripheral with Nordic UART Service `6e400001-b5a3-f393-e0a9-e50e24dcca9e` |

For BLE, write to RX `6e400002-b5a3-f393-e0a9-e50e24dcca9e` and subscribe to notifications on TX `6e400003-b5a3-f393-e0a9-e50e24dcca9e`. The RX queue holds 256 bytes; excess input can be dropped. TX notifications use chunks of up to 20 bytes. `available()` reports buffered input, `read()` returns a byte or -1, and `write(const uint8_t*, size_t)` returns the number accepted. Handle short writes. `BluetoothChanged` does not signal individual bytes. Drain a bounded number in `tick()`.

The example server has no application-level authentication. Keep it off when unused and avoid sending confidential data.

## Audio

| `os.audio` member | Behavior |
|---|---|
| `setVolume(int)` / `volume()` | Clamp to 0–100%, initially 30%. Zero stops an active tone. The classic DAC has four nonzero gain steps |
| `beep(uint16_t hz = 880, uint16_t durationMs = 180)` | Start a tone at 150–5000 Hz for 1–5000 ms. Returns false for invalid parameters, mute, active monitoring or driver failure |
| `monitor(bool enable)` | Start or stop microphone level sampling. Starting stops playback. Stop when leaving the view |
| `listening()` / `level()` | Monitoring flag and smoothed peak-to-peak level 0–100. This is a relative indicator, not a calibrated dB measurement |
| `inputName()` / `outputName()` | Board-specific device labels |

The service samples level at intervals of at least 24 ms. The analog targets read 32 samples per batch; Stick requests 320 samples at 16 kHz. No microphone recordings are stored or uploaded by the app. See [Hardware](HARDWARE.md) before connecting audio modules.

#pragma once

#include <Arduino.h>
#include <IPAddress.h>
#include "Language.h"
#define ARKOS_VERSION "0.5.0-dev"
#ifdef ARKOS_STICK
#ifdef ARKOS_BUTTON_BOARD
#include <TFT_eSPI.h>
#else
#include <M5GFX.h>
#endif
#define ARK_SCREEN_W 240
#define ARK_SCREEN_H 135
#else
#include <TFT_eSPI.h>
#define ARK_SCREEN_W 320
#define ARK_SCREEN_H 240
#endif

namespace Ark {

enum class EventType : uint8_t {
    Down, Tap, Cancel, Home, Minute, WifiChanged, PingFinished, BluetoothChanged,
    SwipeLeft, SwipeRight, Next, Previous, Select, WeatherChanged, SwipeDown, SwipeUp
};

struct Event {
    EventType type;
    int16_t x, y;  // landscape pixels; swipes report the contact origin
};

// All hooks run on the Arduino loop task. Keep them short and return to the kernel.
class Module {
public:
    virtual void begin() {}
    virtual void onEvent(const Event& event) {}
    virtual void tick(uint32_t nowMs) {}
    virtual ~Module() = default;
};

class Desktop : public Module {
public:
    virtual const char* name() const = 0;
    // Validate saved state without starting the desktop. Native code is covered by the app digest.
    virtual bool check() { return true; }
    virtual void serialLine(const char*) {}
    virtual bool busy() const { return false; }
    virtual bool healthy() const { return true; }
    virtual bool canPrompt() const { return false; }
    void begin() override = 0;
};

// The selected desktop supplies this factory. Its object lives for the entire boot.
Desktop& desktop();

class Clock {
public:
    uint32_t now() const;
    bool synced() const;
    int32_t offsetSeconds() const { return _manual?0:_offset; }
    void timeStr(char* buf, size_t size) const;  // HH:MM
    void secondsStr(char* buf, size_t size) const;
    bool manual() const { return _manual; }
    bool setLocal(uint32_t localEpoch); // zero restores network time
    void dateStr(char* buf, size_t size) const;  // Sun, 27 Dec
private:
    friend class Kernel;
    friend class Weather;
    void begin();
    uint32_t _baseEpoch = 0;
    bool _manual = false;
    uint32_t _localBase = 0;
    int32_t _offset = 0;
};

enum class WeatherState : uint8_t { Offline, Syncing, Loading, Current, Failed };

class Weather {
public:
    WeatherState state() const { return _state; }
    bool valid() const { return _valid; }
    float celsius() const { return _temperature; }
    const char* conditions() const;
    const char* status() const;
    void summary(char* text, size_t size) const;
    bool refresh();
    bool manual() const { return _manual; }
    bool setLocal(int degrees,int code); // -1 restores online weather
    int code() const { return _code; }
private:
    friend class Kernel;
    bool poll(uint32_t nowMs, bool online);
    void begin();
    bool _manual=false;
    WeatherState _state = WeatherState::Offline;
    bool _valid = false, _online = false, _request = false;
    uint32_t _since = 0, _generation = 0;
    int _code = -1;
    float _temperature = 0;
};

class Audio {
public:
    uint8_t volume() const { return _volume; }
    void setVolume(int percent);
    bool beep(uint16_t hz = 880, uint16_t durationMs = 180);
    bool monitor(bool enable);
    bool listening() const { return _listening; }
    uint8_t level() const { return _level; }
    const char* inputName() const;
    const char* outputName() const;
private:
    friend class Kernel;
    void poll(uint32_t nowMs);
    bool _listening = false, _playing = false;
    uint8_t _volume = 30, _level = 0;
    uint32_t _end = 0, _sampleAt = 0;
};

enum class WifiState : uint8_t { Off, Connecting, Connected, Disconnected, Failed, TimedOut, Scanning, Scanned, ScanFailed };
enum class PingState : uint8_t { Idle, Pending, Reply, Timeout, Cancelled, Error };

class Wifi {
public:
    bool scan();
    int count() const { return _count; }
    const char* network(int i) const { return i>=0 && i<_count ? _names[i] : nullptr; }
    // true = accepted. The connection completes asynchronously (WifiChanged).
    bool connect(const char* ssid, const char* password = nullptr, uint32_t timeoutMs = 15000);
    bool disconnect();  // also turn the radio off
    bool reconnect(unsigned slot=0);
    bool forget();
    bool saved() const { return _saved; }
    WifiState state() const { return _state; }
    bool connected() const { return _state == WifiState::Connected; }
    IPAddress ip() const;
    IPAddress gateway() const;
    String ssid() const;
    int32_t rssi() const;

    // One ICMP echo at a time. Read pingState() and pingMs() on PingFinished.
    bool ping(IPAddress target, uint32_t timeoutMs = 1000);
    PingState pingState() const { return _ping; }
    uint32_t pingMs() const { return _pingMs; }
private:
    friend class Kernel;
    void poll(uint32_t nowMs);
    bool finishPing();
    WifiState _state = WifiState::Off;
    char _names[16][33]{};
    char _pending[33]{}, _secret[65]{};
    bool _saved=false;
    int _count=0;
    uint32_t _started = 0, _timeout = 0, _lastPoll = 0;
    PingState _ping = PingState::Idle;
    uint32_t _pingMs = 0;
    bool _cancelPing = false;
};

// Classic SPP on ESP32, BLE UART on ESP32-S3. Off until start().
class Bluetooth {
public:
    const char* transport() const {
#if defined(CONFIG_IDF_TARGET_ESP32S3) || defined(ARKOS_BLE)
        return "BLE UART";
#else
        return "Classic SPP";
#endif
    }
    bool start(const char* name = "ArkOS");
    void stop();
    bool enabled() const { return _enabled; }
    bool connected() const;
    bool disconnect();
    int available() const;
    int read();
    size_t write(const uint8_t* data, size_t size);
private:
    bool _enabled = false;
};

enum class Feature { Wifi, Bluetooth, Speaker, Mic, Weather, Count };
class Kernel {
public:
#if defined(ARKOS_STICK) && !defined(ARKOS_BUTTON_BOARD)
    Kernel();
    M5GFX& display;
#else
    TFT_eSPI display;
#endif
    Clock clock;
    Weather weather;
    Audio audio;
    Wifi wifi;
    Bluetooth bluetooth;
    bool enabled(Feature f) const {
#ifdef ARKOS_BUTTON_BOARD
        if (f==Feature::Speaker || f==Feature::Mic) return false;
#endif
        return !(_disabled & (1U<<unsigned(f)));
    }
    void configure(uint8_t disabled) { _disabled=disabled; }

    bool attach(Module& module);  // before begin(); caller owns the object
    void begin(Desktop& desktop, bool diagnostics = false);
    void loop();
    void setBrightness(uint8_t duty);
    uint8_t brightness() const { return _brightness; }
    int battery() const;
    void idleTimeout(uint16_t seconds);
    uint16_t idleTimeout() const { return _idleSeconds; }
    void wake();
    uint32_t freeHeap() const { return ESP.getFreeHeap(); }
    uint64_t uptimeMs() const;

private:
    void startServices();
    bool _checking = false;
    void dispatch(EventType type, int16_t x = 0, int16_t y = 0);
    static constexpr size_t MaxModules = 8;
    Module* _modules[MaxModules] = {};
    size_t _count = 0;
    Desktop* _desktop = nullptr;
    uint8_t _brightness = 0;
    uint16_t _idleSeconds=0;
    uint32_t _activity=0;
    bool _dimmed=false, _suppressTouch=false;
    void backlight(uint8_t duty);
    uint8_t _disabled = 0;
    bool _homeDown = false;
    uint32_t _minute = 0;
    WifiState _lastWifi = WifiState::Off;
    bool _btEnabled = false, _btConnected = false;
};

extern Kernel os;

}  // namespace Ark

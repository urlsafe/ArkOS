#pragma once

#include <Arduino.h>
#include <IPAddress.h>
#include <TFT_eSPI.h>

#define ARKOS_VERSION "0.2.0"
#define ARK_SCREEN_W 320
#define ARK_SCREEN_H 240

namespace Ark {

enum class EventType : uint8_t {
    Down, Tap, Cancel, Home, Minute, WifiChanged, PingFinished, BluetoothChanged
};

struct Event {
    EventType type;
    int16_t x, y;  // landscape pixels, for Down / Tap / Cancel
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
    void begin() override = 0;
};

// The selected desktop supplies this factory. Its object lives for the entire boot.
Desktop& desktop();

class Clock {
public:
    uint32_t now() const;
    void timeStr(char* buf, size_t size) const;  // HH:MM
    void dateStr(char* buf, size_t size) const;  // Sun, 27 Dec
private:
    friend class Kernel;
    void begin();
    uint32_t _baseEpoch = 0;
};

enum class WifiState : uint8_t { Off, Connecting, Connected, Disconnected, Failed, TimedOut };
enum class PingState : uint8_t { Idle, Pending, Reply, Timeout, Cancelled, Error };

class Wifi {
public:
    // true = accepted. The connection completes asynchronously (WifiChanged).
    bool connect(const char* ssid, const char* password = nullptr, uint32_t timeoutMs = 15000);
    bool disconnect();  // also turn the radio off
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
    uint32_t _started = 0, _timeout = 0, _lastPoll = 0;
    PingState _ping = PingState::Idle;
    uint32_t _pingMs = 0;
    bool _cancelPing = false;
};

// Classic Bluetooth, Serial Port Profile (SPP) server. Off until start().
class Bluetooth {
public:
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

class Kernel {
public:
    TFT_eSPI display;
    Clock clock;
    Wifi wifi;
    Bluetooth bluetooth;

    bool attach(Module& module);  // before begin(); caller owns the object
    void begin(Desktop& desktop);
    void loop();
    void setBrightness(uint8_t duty);
    uint8_t brightness() const { return _brightness; }
    uint32_t freeHeap() const { return ESP.getFreeHeap(); }
    uint64_t uptimeMs() const;

private:
    void dispatch(EventType type, int16_t x = 0, int16_t y = 0);
    static constexpr size_t MaxModules = 8;
    Module* _modules[MaxModules] = {};
    size_t _count = 0;
    Desktop* _desktop = nullptr;
    uint8_t _brightness = 0;
    bool _homeDown = false;
    uint32_t _minute = 0;
    WifiState _lastWifi = WifiState::Off;
    bool _btEnabled = false, _btConnected = false;
};

extern Kernel os;

}  // namespace Ark

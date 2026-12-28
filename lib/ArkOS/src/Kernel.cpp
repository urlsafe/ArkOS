#include "ArkOS.h"
#include "Boot.h"
#ifdef ARKOS_STICK
#include <M5Unified.h>
#else
#include "internal/Touch.h"
#endif
#include <esp_timer.h>

namespace Ark {

Kernel os;
#ifdef ARKOS_STICK
Kernel::Kernel() : display(M5.Display) {}
#else
static ArkTouch touch;
#endif

bool Kernel::attach(Module& module) {
    if (_desktop || _count == MaxModules) return false;
    for (size_t i = 0; i < _count; ++i) {
        if (_modules[i] == &module) return false;
    }
    _modules[_count++] = &module;
    return true;
}

void Kernel::begin(Desktop& desktop, bool diagnostics) {
    if (_desktop) return;
    _desktop = &desktop;
#ifdef ARKOS_STICK
#ifdef ARKOS_PLUS2
    pinMode(4, OUTPUT);
    digitalWrite(4, HIGH); // keep battery power latched
#endif
    auto cfg = M5.config();
    cfg.internal_imu = cfg.internal_rtc = cfg.output_power = false;
    cfg.external_display_value = 0;
#ifdef ARKOS_PLUS2
    cfg.fallback_board = m5::board_t::board_M5StickCPlus2;
#else
    cfg.fallback_board = m5::board_t::board_M5StickS3;
#endif
    M5.begin(cfg);
    display.setRotation(1);
    display.setTextWrap(false);
#endif
    Serial.begin(115200);

#ifndef ARKOS_STICK
    ledcSetup(PWM_CH_BL, PWM_FREQ_BL, PWM_RES_BL);
    ledcAttachPin(PIN_TFT_BL, PWM_CH_BL);
    setBrightness(0);
    display.init();
    display.setRotation(ARK_ROTATION);
    display.writecommand(0x36);  // MADCTL for the two landscape CYD variants
#if defined(ARKOS_PANEL_ST7789)
    display.writedata(TFT_RGB_ORDER == TFT_BGR ? 0x68 : 0x60);
#else
    display.writedata(0x28);
#endif
    display.setSwapBytes(true);
    display.setTextWrap(false);
    display.fillScreen(TFT_BLACK);
    touch.begin();
    pinMode(PIN_BOOT_BTN, INPUT_PULLUP);
#endif
    setBrightness(255);
    _checking = diagnostics;
    if (_checking) Boot::start();
    else startServices();
}

void Kernel::startServices() {
    Serial.printf("\n[ark] ArkOS %s, desktop: %s\n", ARKOS_VERSION, _desktop->name());
    clock.begin();
    _minute = clock.now() / 60;
    for (size_t i = 0; i < _count; ++i) _modules[i]->begin();
    _desktop->begin();
}

void Kernel::dispatch(EventType type, int16_t x, int16_t y) {
    const Event event{type, x, y};
    for (size_t i = 0; i < _count; ++i) _modules[i]->onEvent(event);
    _desktop->onEvent(event);
}

void Kernel::loop() {
    if (!_desktop) return;
    if (_checking) {
        if (Boot::poll(*_desktop)) {
            _checking=false;
            startServices();
        }
        delay(5);
        return;
    }
    wifi.poll(millis());
    if (wifi.state() != _lastWifi) {
        _lastWifi = wifi.state();
        dispatch(EventType::WifiChanged);
    }
    if (wifi.finishPing()) dispatch(EventType::PingFinished);
    if (weather.poll(millis(), wifi.connected())) dispatch(EventType::WeatherChanged);
    audio.poll(millis());

    const bool client = bluetooth.connected();
    if (_btEnabled != bluetooth.enabled() || _btConnected != client) {
        _btEnabled = bluetooth.enabled();
        _btConnected = client;
        dispatch(EventType::BluetoothChanged);
    }

    const uint32_t minute = clock.now() / 60;
    if (minute != _minute) {
        _minute = minute;
        dispatch(EventType::Minute);
    }
#ifdef ARKOS_STICK
    M5.update();
    if (M5.BtnA.wasClicked()) dispatch(EventType::Select);
    if (M5.BtnB.wasClicked()) dispatch(EventType::Next);
    if (M5.BtnA.wasHold()) dispatch(EventType::Home);
    if (M5.BtnB.wasHold()) dispatch(EventType::Previous);
#else
    const bool home = digitalRead(PIN_BOOT_BTN) == LOW;
    if (home && !_homeDown) dispatch(EventType::Home);
    _homeDown = home;

    int16_t x = 0, y = 0;
    switch (touch.poll(x, y)) {
        case TouchEvent::Down:    dispatch(EventType::Down, x, y); break;
        case TouchEvent::Tap:     dispatch(EventType::Tap, x, y); break;
        case TouchEvent::Release: dispatch(EventType::Cancel, x, y); break;
        case TouchEvent::SwipeLeft: dispatch(EventType::SwipeLeft, x, y); break;
        case TouchEvent::SwipeRight: dispatch(EventType::SwipeRight, x, y); break;
        case TouchEvent::SwipeDown: dispatch(EventType::SwipeDown, x, y); break;
        case TouchEvent::SwipeUp: dispatch(EventType::SwipeUp, x, y); break;
        case TouchEvent::None:    break;
    }
#endif
    for (size_t i = 0; i < _count; ++i) _modules[i]->tick(millis());
    _desktop->tick(millis());
    delay(4);
}

void Kernel::setBrightness(uint8_t duty) {
#ifdef ARKOS_STICK
    display.setBrightness(duty);
#else
    ledcWrite(PWM_CH_BL, duty);
#endif
    _brightness = duty;
}

uint64_t Kernel::uptimeMs() const {
    return esp_timer_get_time() / 1000ULL;
}

}  // namespace Ark

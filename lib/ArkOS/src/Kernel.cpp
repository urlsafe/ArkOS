#include "ArkOS.h"
#include "internal/Touch.h"
#include <esp_timer.h>

namespace Ark {

Kernel os;
static ArkTouch touch;

bool Kernel::attach(Module& module) {
    if (_desktop || _count == MaxModules) return false;
    for (size_t i = 0; i < _count; ++i) {
        if (_modules[i] == &module) return false;
    }
    _modules[_count++] = &module;
    return true;
}

void Kernel::begin(Desktop& desktop) {
    if (_desktop) return;
    _desktop = &desktop;
    Serial.begin(115200);
    Serial.printf("\n[ark] ArkOS %s, desktop: %s\n", ARKOS_VERSION, desktop.name());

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
    clock.begin();
    _minute = clock.now() / 60;
    setBrightness(255);

    for (size_t i = 0; i < _count; ++i) _modules[i]->begin();
    desktop.begin();
}

void Kernel::dispatch(EventType type, int16_t x, int16_t y) {
    const Event event{type, x, y};
    for (size_t i = 0; i < _count; ++i) _modules[i]->onEvent(event);
    _desktop->onEvent(event);
}

void Kernel::loop() {
    if (!_desktop) return;
    wifi.poll(millis());
    if (wifi.state() != _lastWifi) {
        _lastWifi = wifi.state();
        dispatch(EventType::WifiChanged);
    }
    if (wifi.finishPing()) dispatch(EventType::PingFinished);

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
    const bool home = digitalRead(PIN_BOOT_BTN) == LOW;
    if (home && !_homeDown) dispatch(EventType::Home);
    _homeDown = home;

    int16_t x = 0, y = 0;
    switch (touch.poll(x, y)) {
        case TouchEvent::Down:    dispatch(EventType::Down, x, y); break;
        case TouchEvent::Tap:     dispatch(EventType::Tap, x, y); break;
        case TouchEvent::Release: dispatch(EventType::Cancel, x, y); break;
        case TouchEvent::None:    break;
    }
    for (size_t i = 0; i < _count; ++i) _modules[i]->tick(millis());
    _desktop->tick(millis());
    delay(4);
}

void Kernel::setBrightness(uint8_t duty) {
    ledcWrite(PWM_CH_BL, duty);
    _brightness = duty;
}

uint64_t Kernel::uptimeMs() const {
    return esp_timer_get_time() / 1000ULL;
}

}  // namespace Ark

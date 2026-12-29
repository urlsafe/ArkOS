#include "ArkOS.h"
#include "Boot.h"
#include "Target.h"
#include "Storage.h"
#if defined(ARKOS_BUTTON_BOARD)
#include "internal/ButtonInput.h"
#elif defined(ARKOS_STICK)
#include <M5Unified.h>
#else
#include "internal/Touch.h"
#endif
#include <esp_timer.h>

namespace Ark {

Kernel os;
#ifdef ARKOS_BUTTON_BOARD
static ButtonInput buttons;
#elif defined(ARKOS_STICK)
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
#ifdef ARKOS_BUTTON_BOARD
    buttons.begin();
    ledcSetup(0,5000,8);
    ledcAttachPin(ARK_BL,0);
    ledcWrite(0,0);
    display.init(); display.setRotation(1);
    display.fillScreen(TFT_BLACK);
    display.setViewport((display.width()-240)/2,(display.height()-135)/2,240,135,true);
    display.setTextWrap(false);
#elif defined(ARKOS_STICK)
#ifdef ARKOS_PLUS2
    pinMode(4, OUTPUT);
    digitalWrite(4, HIGH); // keep battery power latched
#endif
    auto cfg = M5.config();
    cfg.internal_imu = cfg.internal_rtc = cfg.output_power = false;
    cfg.external_display_value = 0;
#ifdef ARKOS_CARDPUTER
    cfg.fallback_board = m5::board_t::board_M5Cardputer;
#elif defined(ARKOS_STICK_PLUS)
    cfg.fallback_board = m5::board_t::board_M5StickCPlus;
#elif defined(ARKOS_PLUS2)
    cfg.fallback_board = m5::board_t::board_M5StickCPlus2;
#else
    cfg.fallback_board = m5::board_t::board_M5StickS3;
#endif
    M5.begin(cfg);
#ifdef ARKOS_CARDPUTER
    // Original Cardputer matrix: ; and . navigate, Enter selects, Del returns.
    for (int pin:{8,9,11}) pinMode(pin,OUTPUT);
    for (int pin:{6,7,0}) pinMode(pin,INPUT_PULLUP);
#endif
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
    loadLanguage();
    _checking = diagnostics;
    if (_checking) Boot::start();
    else { Storage::probe(); startServices(); }
}

void Kernel::startServices() {
    if (Boot::skipped()) Storage::probe();
    else Storage::start();
    loadLanguage();
    Serial.printf("[storage] %s\n",Storage::name());
    Serial.println("ArkOS-board:" ARKOS_BOARD ";");
    Serial.printf("\n[ark] ArkOS %s, desktop: %s\n", ARKOS_VERSION, _desktop->name());
    clock.begin();
    weather.begin();
    Records nv;
    if (nv.begin("arkui",true,nullptr)) {
        if (nv.getBytesLength("idle")==2) nv.getBytes("idle",&_idleSeconds,2);
        nv.end();
    }
    _activity=millis();
    _minute = clock.now() / 60;
    for (size_t i = 0; i < _count; ++i) _modules[i]->begin();
    _desktop->begin();
}

void Kernel::dispatch(EventType type, int16_t x, int16_t y) {
    if (type==EventType::Down || type==EventType::Select || type==EventType::Home || type==EventType::Next || type==EventType::Previous) {
        bool asleep=_dimmed && millis()-_activity>=uint32_t(_idleSeconds)*1000;
        wake();
        _suppressTouch=asleep && type==EventType::Down;
        if (asleep) return;
    }
    if (_suppressTouch && (type==EventType::Tap || type==EventType::Cancel || type==EventType::SwipeUp || type==EventType::SwipeDown || type==EventType::SwipeRight || type==EventType::SwipeLeft)) {
        _suppressTouch=false; return;
    }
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
#ifdef ARKOS_BUTTON_BOARD
    EventType action;
    if (buttons.poll(action)) dispatch(action);
#elif defined(ARKOS_CARDPUTER)
    M5.update();
    static uint8_t pending=0,stable=0;
    static uint32_t changed=0;
    uint8_t state=0;
    for (int row=0;row<4;++row) {
        digitalWrite(8,row&1); digitalWrite(9,(row>>1)&1); digitalWrite(11,LOW);
        delayMicroseconds(3);
        if (row<2 && !digitalRead(6)) state|=1<<row;
        if ((row==1 || row==3) && !digitalRead(7)) state|=row==1?4:8;
    }
    if (pending!=state) { pending=state; changed=millis(); }
    if (millis()-changed>=25 && stable!=pending) {
        stable=pending;
        if (stable==1) dispatch(EventType::Next);
        if (stable==2) dispatch(EventType::Previous);
        if (stable==4) dispatch(EventType::Select);
        if (stable==8) dispatch(EventType::Home);
    }
#elif defined(ARKOS_STICK)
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
    if (_idleSeconds && _brightness) {
        uint32_t elapsed=millis()-_activity;
        if (elapsed>=uint32_t(_idleSeconds)*500) {
            _dimmed=true;
            backlight(elapsed>=uint32_t(_idleSeconds)*1000?0:min(int(_brightness),16));
        }
    }
    delay(4);
}

void Kernel::setBrightness(uint8_t duty) {
    _brightness=duty; wake();
}
void Kernel::wake() { _activity=millis(); _dimmed=false; backlight(_brightness); }
void Kernel::idleTimeout(uint16_t seconds) {
    Records nv;
    if (!nv.begin("arkui",false,nullptr)) return;
    if (nv.putBytes("idle",&seconds,2)==2) _idleSeconds=seconds;
    nv.end(); wake();
}
int Kernel::battery() const {
#if defined(ARKOS_STICK) && defined(ARDUINO_ARCH_ESP32) && !defined(ARKOS_BUTTON_BOARD)
    static uint32_t last=0;
    static int pct=-1;
    if (!last || millis()-last>10000) {
        last=millis(); int value=M5.Power.getBatteryLevel();
        pct=value<0 || value>100?-1:value;
    }
    return pct;
#else
    return -1;
#endif
}
void Kernel::backlight(uint8_t duty) {
    static int last=-1;
    if (last==duty) return;
    last=duty;
#ifdef ARKOS_BUTTON_BOARD
    ledcWrite(0,duty);
#elif defined(ARKOS_STICK)
    display.setBrightness(duty);
#else
    ledcWrite(PWM_CH_BL, duty);
#endif
}

uint64_t Kernel::uptimeMs() const {
    return esp_timer_get_time() / 1000ULL;
}

}  // namespace Ark

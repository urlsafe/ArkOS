#ifndef ARKOS_STICK
#include "Touch.h"

namespace {

inline uint16_t mid3(uint16_t a[5]) {
    for (int i = 0; i < 4; i++) {
        for (int j = i + 1; j < 5; j++) {
            if (a[j] < a[i]) {
                uint16_t t = a[i];
                a[i] = a[j];
                a[j] = t;
            }
        }
    }
    return (uint16_t)((a[1] + a[2] + a[3]) / 3);
}

}  // namespace

void ArkTouch::begin() {
    pinMode(PIN_TOUCH_CS, OUTPUT);
    digitalWrite(PIN_TOUCH_CS, HIGH);
    pinMode(PIN_TOUCH_CLK, OUTPUT);
    digitalWrite(PIN_TOUCH_CLK, LOW);
    pinMode(PIN_TOUCH_MOSI, OUTPUT);
    digitalWrite(PIN_TOUCH_MOSI, LOW);
    pinMode(PIN_TOUCH_MISO, INPUT);
    pinMode(PIN_TOUCH_IRQ, INPUT);
}

uint16_t ArkTouch::readChannel(uint8_t cmd) {
    uint16_t res = 0;
    digitalWrite(PIN_TOUCH_CLK, LOW);
    for (int8_t i = 7; i >= 0; i--) {
        digitalWrite(PIN_TOUCH_MOSI, (cmd >> i) & 0x01);
        delayMicroseconds(1);
        digitalWrite(PIN_TOUCH_CLK, HIGH);
        delayMicroseconds(1);
        digitalWrite(PIN_TOUCH_CLK, LOW);
    }
    digitalWrite(PIN_TOUCH_MOSI, LOW);
    delayMicroseconds(2);
    // Clock 9 = BUSY (ignored); DB11 appears on the falling edge of clock 9.
    digitalWrite(PIN_TOUCH_CLK, HIGH);
    delayMicroseconds(1);
    digitalWrite(PIN_TOUCH_CLK, LOW);
    delayMicroseconds(1);
    for (int8_t i = 11; i >= 0; i--) {
        digitalWrite(PIN_TOUCH_CLK, HIGH);
        delayMicroseconds(1);
        if (digitalRead(PIN_TOUCH_MISO)) res |= (1U << i);
        digitalWrite(PIN_TOUCH_CLK, LOW);
        delayMicroseconds(1);
    }
    // Drain the 3 trailing clocks
    for (int8_t i = 0; i < 3; i++) {
        digitalWrite(PIN_TOUCH_CLK, HIGH);
        delayMicroseconds(1);
        digitalWrite(PIN_TOUCH_CLK, LOW);
        delayMicroseconds(1);
    }
    return res;
}

bool ArkTouch::readRaw(uint16_t& rawX, uint16_t& rawY) {
    if (digitalRead(PIN_TOUCH_IRQ) == HIGH) return false;

    digitalWrite(PIN_TOUCH_CS, LOW);
    delayMicroseconds(2);

    uint16_t z1 = readChannel(0xB1);
    uint16_t z2 = readChannel(0xC1);
    int16_t z = (int16_t)z1 + 4095 - (int16_t)z2;
    if (z < 350) {
        readChannel(0x90);  // power down, re-enable PENIRQ
        digitalWrite(PIN_TOUCH_CS, HIGH);
        return false;
    }

    uint16_t xs[5], ys[5];
    for (int i = 0; i < 5; i++) {
        xs[i] = readChannel(0xD1);
        ys[i] = readChannel(0x91);
    }
    readChannel(0x90);  // keep PENIRQ active for the next touch
    digitalWrite(PIN_TOUCH_CS, HIGH);

    // A release during the sample burst can leave unloaded ADC readings in the
    // middle of the filter. End the gesture at its previous valid coordinate.
    delayMicroseconds(3);
    if (digitalRead(PIN_TOUCH_IRQ) == HIGH) return false;

    rawX = mid3(xs);
    rawY = mid3(ys);
    return true;
}

void ArkTouch::mapToScreen(uint16_t rawX, uint16_t rawY, int16_t& sx, int16_t& sy) const {
    // 0x91 channel (rawY) runs along the 320 px side, 0xD1 (rawX) along 240 px.
    int32_t mx = (int32_t)map((int32_t)rawY, (int32_t)CAL_X_MIN, (int32_t)CAL_X_MAX, 0, ARK_SCREEN_W - 1);
    int32_t my = (int32_t)map((int32_t)rawX, (int32_t)CAL_Y_MIN, (int32_t)CAL_Y_MAX, 0, ARK_SCREEN_H - 1);
    sx = (int16_t)constrain(mx, 0, ARK_SCREEN_W - 1);
    sy = (int16_t)constrain(my, 0, ARK_SCREEN_H - 1);
}

TouchEvent ArkTouch::poll(int16_t& x, int16_t& y) {
    const uint32_t now = millis();
    uint16_t rx = 0, ry = 0;
    bool pressed = false;
    if (digitalRead(PIN_TOUCH_IRQ) == LOW) pressed = readRaw(rx, ry);

    if (pressed) {
        int16_t sx = 0, sy = 0;
        mapToScreen(rx, ry, sx, sy);
        if (!_down) {
            // Reject contact bounce, but allow distinct taps separated by 20 ms.
            if (_hasLastRelease && (now - _lastReleaseMs) < 10) return TouchEvent::None;
            _down = true;
            _dragged = false;
            _startX = _lastX = sx;
            _startY = _lastY = sy;
            _startMs = now;
            x = sx;
            y = sy;
            return TouchEvent::Down;
        }
        _lastX = sx;
        _lastY = sy;
        if (abs(sx - _startX) > 18 || abs(sy - _startY) > 18) _dragged = true;
        return TouchEvent::None;
    }

    if (_down) {
        _down = false;
        _lastReleaseMs = now;
        _hasLastRelease = true;
        x = _lastX;
        y = _lastY;
        const uint32_t held = now - _startMs;
        if (!_dragged && held >= 12 && held <= 2000) return TouchEvent::Tap;
        const int dx = x - _startX, dy = y - _startY;
        if (held <= 1000) {
            TouchEvent swipe = TouchEvent::Release;
            if (abs(dx) >= 54 && abs(dx) >= abs(dy) * 2)
                swipe = dx < 0 ? TouchEvent::SwipeLeft : TouchEvent::SwipeRight;
            else if (abs(dy) >= 48 && abs(dy) >= abs(dx) * 2)
                swipe = dy < 0 ? TouchEvent::SwipeUp : TouchEvent::SwipeDown;
            if (swipe != TouchEvent::Release) { x = _startX; y = _startY; return swipe; }
        }
        return TouchEvent::Release;
    }
    return TouchEvent::None;
}
#endif

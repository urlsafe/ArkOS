#pragma once
#include <Arduino.h>
#include "Cyd.h"

// Bit-banged XPT2046 resistive touch driver for the CYD.
// Uses its own GPIO bus (CLK 25 / MOSI 32 / MISO 39 / CS 33 / IRQ 36) so it can
// never fight with the display's HSPI traffic.
enum class TouchEvent : uint8_t {
    None,     // nothing happened this poll
    Down,     // finger just touched the panel
    Tap,      // clean short press released -> (x, y) valid
    Release,  // released after a drag / long hold -> treat as cancel
    SwipeLeft, SwipeRight, SwipeDown, SwipeUp,
};

class ArkTouch {
public:
    void begin();
    TouchEvent poll(int16_t& x, int16_t& y);

    // Default landscape calibration (XPT2046 channels 0x91 -> X, 0xD1 -> Y)
#if defined(ARKOS_E32R28T)
    static constexpr uint16_t CAL_X_MIN = 493;
    static constexpr uint16_t CAL_X_MAX = 3398;
    static constexpr uint16_t CAL_Y_MIN = 706;
    static constexpr uint16_t CAL_Y_MAX = 3446;
#else
    static constexpr uint16_t CAL_X_MIN = 200;
    static constexpr uint16_t CAL_X_MAX = 3700;
    static constexpr uint16_t CAL_Y_MIN = 240;
    static constexpr uint16_t CAL_Y_MAX = 3800;
#endif

private:
    uint16_t readChannel(uint8_t cmd);
    bool readRaw(uint16_t& rawX, uint16_t& rawY);
    void mapToScreen(uint16_t rawX, uint16_t rawY, int16_t& sx, int16_t& sy) const;

    bool _down = false;
    bool _dragged = false;
    int16_t _startX = 0, _startY = 0;
    int16_t _lastX = 0, _lastY = 0;
    uint32_t _startMs = 0;
    uint32_t _lastReleaseMs = 0;
    bool _hasLastRelease = false;
};

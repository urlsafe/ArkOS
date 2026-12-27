#pragma once
#include <Arduino.h>

// ---------------------------------------------------------------------------
// Cheap Yellow Display (CYD) hardware configuration
// ---------------------------------------------------------------------------

#include <ArkOS.h>
#define ARK_ROTATION 1

// CYD hardware (ESP32-2432S028R / E32R28T share the same LCD + touch wiring).
// Display SPI pins live in include/User_Setup.h (TFT_eSPI).
#define PIN_TFT_BL     21
#if defined(ARKOS_S3_16MB)
#define PIN_TOUCH_CS   4
#define PIN_TOUCH_CLK  5
#define PIN_TOUCH_MOSI 6
#define PIN_TOUCH_MISO 7
#define PIN_TOUCH_IRQ  15
#else
#define PIN_TOUCH_CS   33
#define PIN_TOUCH_CLK  25
#define PIN_TOUCH_MOSI 32
#define PIN_TOUCH_MISO 39
#define PIN_TOUCH_IRQ  36
#endif
#define PIN_BOOT_BTN   0

// Backlight PWM (LEDC, Arduino-ESP32 2.x API)
#define PWM_CH_BL    0
#define PWM_FREQ_BL  5000
#define PWM_RES_BL   8

#pragma once

// ArkOS user setup for TFT_eSPI (loaded via -include in platformio.ini).
// Hardware: Cheap Yellow Display (ESP32-2432S028R / E32R28T), 2.8" 240x320
// ILI9341 (or ST7789) over HSPI + XPT2046 resistive touch (driven separately
// by ArkOS, so TFT_eSPI's own touch support is intentionally disabled).

#define DISABLE_ALL_LIBRARY_WARNINGS
#define USER_SETUP_INFO "ARKOS-CYD"

#if defined(ARKOS_PANEL_ST7789)
  #define ST7789_DRIVER
#else
  #define ILI9341_2_DRIVER
#endif
#if defined(ARKOS_PANEL_ST7789) && defined(ARKOS_E32R28T)
  #define TFT_RGB_ORDER TFT_RGB
#else
  #define TFT_RGB_ORDER TFT_BGR
#endif
#define TFT_INVERSION_OFF

#define TFT_WIDTH  240
#define TFT_HEIGHT 320
#define SPI_FREQUENCY 40000000

// TFT_BL is deliberately not defined: ArkOS owns the backlight (LEDC PWM on
// GPIO 21) so it can fade the panel at boot and on idle.
#if defined(ARKOS_S3_16MB)
// DevKitC-1 N16, external SPI ILI9341. Avoid USB, flash and OPI PSRAM pins.
#define TFT_MISO 13
#define TFT_MOSI 11
#define TFT_SCLK 12
#define TFT_CS   10
#define TFT_DC    9
#define TFT_RST   8
#else
#define TFT_MISO 12
#define TFT_MOSI 13
#define TFT_SCLK 14
#define TFT_CS   15
#define TFT_DC    2
#define TFT_RST  -1

#define USE_HSPI_PORT
#endif

// Fonts
#define LOAD_GLCD
#define LOAD_FONT2
#define LOAD_FONT4
#define SMOOTH_FONT

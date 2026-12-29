#pragma once
// ST7789 compact UI; larger panels use a centred viewport.
#define DISABLE_ALL_LIBRARY_WARNINGS
#define ST7789_DRIVER
#define TFT_INVERSION_ON
#define TFT_RGB_ORDER TFT_RGB
#define TFT_MISO -1
#define LOAD_GLCD
#define LOAD_FONT2
#define LOAD_FONT4
#define SPI_FREQUENCY 27000000
#if defined(ARKOS_TEMBED) || defined(ARKOS_WAVESHARE)
#define TFT_WIDTH 170
#define TFT_HEIGHT 320
#define ARK_A 0
#if defined(ARKOS_TEMBED)
#define TFT_MOSI 11
#define TFT_SCLK 12
#define TFT_CS 10
#define TFT_DC 13
#define TFT_RST 9
#define ARK_BL 15
#define ARKOS_AUX_RX 18
#define ARKOS_AUX_TX 8
#define ARKOS_RADIO_CS 17
#define ARKOS_RADIO_CLK 40
#define ARKOS_RADIO_MOSI 41
#define ARKOS_RADIO_MISO 38
#else
#define TFT_MOSI 45
#define TFT_SCLK 40
#define TFT_CS 42
#define TFT_DC 41
#define TFT_RST 39
#define ARK_BL 48
#define ARK_B 4
#define ARKOS_AUX_RX 8
#define ARKOS_AUX_TX 9
#endif
#else
#define TFT_WIDTH 135
#define TFT_HEIGHT 240
#if !defined(ARKOS_CUSTOM_PINS)
#if defined(ARKOS_BUTTON_S3)
#define TFT_MOSI 11
#define TFT_SCLK 12
#define TFT_CS 10
#define TFT_DC 9
#define TFT_RST 8
#define ARK_BL 7
#define ARK_A 4
#define ARK_B 5
#define ARKOS_AUX_RX 41
#define ARKOS_AUX_TX 42
#else
#define TFT_MOSI 23
#define TFT_SCLK 18
#define TFT_CS 21
#define TFT_DC 19
#define TFT_RST 22
#define ARK_BL 25
#define ARK_A 32
#define ARK_B 33
#define ARKOS_AUX_RX 27
#define ARKOS_AUX_TX 26
#endif
#endif
#endif

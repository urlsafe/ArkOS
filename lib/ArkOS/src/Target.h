#pragma once
// Monotonically increase for every published OTA revision, including dev builds.
#define ARKOS_BUILD 1
#if defined(ARKOS_CARDPUTER)
#define ARKOS_BOARD "cardputer"
#elif defined(ARKOS_TEMBED)
#define ARKOS_BOARD "t-embed"
#elif defined(ARKOS_WAVESHARE)
#define ARKOS_BOARD "waveshare-s3-lcd-147"
#elif defined(ARKOS_STICK_PLUS)
#define ARKOS_BOARD "stickc-plus"
#elif defined(ARKOS_CUSTOM_BOARD)
#define ARKOS_BOARD ARKOS_CUSTOM_BOARD
#elif defined(ARKOS_BUTTON_S3)
#define ARKOS_BOARD "buttons-s3"
#elif defined(ARKOS_BUTTON_BOARD)
#define ARKOS_BOARD "buttons-esp32"
#elif defined(ARKOS_PLUS2_SD)
#define ARKOS_BOARD "stickc-plus2-sd"
#elif defined(ARKOS_PLUS2)
#define ARKOS_BOARD "stickc-plus2"
#elif defined(ARKOS_STICKS3)
#define ARKOS_BOARD "sticks3"
#elif defined(ARKOS_S3_16MB)
#define ARKOS_BOARD "s3-16mb-ili9341"
#elif defined(ARKOS_E32R28T) && defined(ARKOS_PANEL_ST7789)
#define ARKOS_BOARD "e32r28t-st7789"
#elif defined(ARKOS_E32R28T)
#define ARKOS_BOARD "e32r28t-ili9341"
#elif defined(ARKOS_PANEL_ST7789)
#define ARKOS_BOARD "st7789"
#else
#define ARKOS_BOARD "ili9341"
#endif

#pragma once
#include <ArkOS.h>

namespace Apps {
constexpr uint16_t Background = 0x0884, Card = 0x1108, Highlight = 0x21ca, Accent = 0x3359;
constexpr uint16_t White = 0xffff, Mint = 0x4f5a, Muted = 0xadd9, Blue = 0x55ff, Amber = 0xfdac;

inline void label(const char* s, int x, int y, uint16_t fg = White, uint16_t bg = Background,
                  uint8_t datum = MC_DATUM, uint8_t font = 2) {
    auto& d = Ark::os.display;
    if (d.fontLoaded) d.unloadFont();
    d.setTextDatum(datum);
    d.setTextColor(fg, bg);
    d.drawString(s, x, y, font);
}

inline void button(int x, int y, int w, int h, const char* title, bool accent = false) {
    const auto bg = accent ? Accent : Highlight;
    Ark::os.display.fillRoundRect(x+2, y+2, w-4, h-4, 6, bg);
    label(title, x+w/2, y+h/2, White, bg);
}

inline void header(const char* title) {
    auto& d = Ark::os.display;
    d.fillRect(0, 0, 320, 204, Background);
    label(title, 14, 20, White, Background, ML_DATUM, 4);
    d.fillRoundRect(280, 5, 32, 30, 8, Highlight);
    for (int i=0; i<2; ++i) {
        d.drawLine(290+i, 14, 302+i, 26, White);
        d.drawLine(290+i, 26, 302+i, 14, White);
    }
}
} // namespace Apps

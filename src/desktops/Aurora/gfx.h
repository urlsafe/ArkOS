#pragma once
#include <ArkOS.h>
#include "ark_theme.h"

extern TFT_eSPI& tft;

namespace AuroraFonts {
extern const uint8_t* const body;
extern const uint8_t* const button;
extern const uint8_t* const title;
}

namespace Ark {

// --- Colour helpers ---------------------------------------------------------
uint16_t lerp565(uint16_t a, uint16_t b, uint8_t t);       // t = 0..255
uint16_t lerp565f(uint16_t a, uint16_t b, float t);        // t = 0.0..1.0
inline uint16_t blend565(uint16_t fg, uint16_t bg, uint8_t alpha) { return lerp565(bg, fg, alpha); }

// Safe rounded-rect wrappers: radius is clamped so tiny rects never misdraw
void fillRoundRect(int x, int y, int w, int h, int r, uint16_t color);
void drawRoundRect(int x, int y, int w, int h, int r, uint16_t color);

// --- Primitives -------------------------------------------------------------
void fillQuad(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3, uint16_t color);
void drawThickLine(float x0, float y0, float x1, float y1, float thickness, uint16_t color);
void fillVGradientRect(int x, int y, int w, int h, uint16_t top, uint16_t bottom);
void fillGradientRoundRect(int x, int y, int w, int h, int r, uint16_t cTL, uint16_t cBR);
// Flat-colour rounded rect with only the top corners rounded
void fillTopRoundedRect(int x, int y, int w, int h, int r, uint16_t top, uint16_t bottom);

// --- Text (VLW smooth fonts) ------------------------------------------------
void drawText(const uint8_t* font, const char* s, int x, int y, uint16_t fg, uint16_t bg, uint8_t datum = TL_DATUM);
int  textWidth(const uint8_t* font, const char* s);

// --- Brand graphics ---------------------------------------------------------
// Stylised "A" emblem fitted into the box (x, y, w, h)
void drawArkEmblem(float x, float y, float w, float h, uint16_t color);
// Gradient rounded-square badge with the white emblem
void drawArkBadge(int x, int y, int size, bool pressed = false);
// Gear glyph: outer radius R (teeth included); the centre hole is painted with holeColor
void drawGearGlyph(int cx, int cy, float R, uint16_t color, uint16_t holeColor);

}  // namespace Ark

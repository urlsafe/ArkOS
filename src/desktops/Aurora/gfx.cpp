#include "gfx.h"
#include <math.h>

using namespace Ark;

TFT_eSPI& tft = Ark::os.display;

namespace {

inline int iround(float v) { return (int)lroundf(v); }

void fillTri(float ax, float ay, float bx, float by, float cx, float cy, uint16_t color) {
    tft.fillTriangle(iround(ax), iround(ay), iround(bx), iround(by), iround(cx), iround(cy), color);
}

}  // namespace

namespace Ark {

// ---------------------------------------------------------------------------
// Colour helpers
// ---------------------------------------------------------------------------

uint16_t lerp565(uint16_t a, uint16_t b, uint8_t t) {
    int ar = (a >> 11) & 0x1F, ag = (a >> 5) & 0x3F, ab = a & 0x1F;
    int br = (b >> 11) & 0x1F, bg = (b >> 5) & 0x3F, bb = b & 0x1F;
    int r = ar + ((br - ar) * t) / 255;
    int g = ag + ((bg - ag) * t) / 255;
    int bl = ab + ((bb - ab) * t) / 255;
    return (uint16_t)((r << 11) | (g << 5) | bl);
}

uint16_t lerp565f(uint16_t a, uint16_t b, float t) {
    if (t <= 0.0f) return a;
    if (t >= 1.0f) return b;
    return lerp565(a, b, (uint8_t)(t * 255.0f + 0.5f));
}

// ---------------------------------------------------------------------------
// Primitives
// ---------------------------------------------------------------------------

void fillRoundRect(int x, int y, int w, int h, int r, uint16_t color) {
    if (w <= 0 || h <= 0) return;
    r = min(r, min(w, h) / 2);
    if (r <= 0) {
        tft.fillRect(x, y, w, h, color);
        return;
    }
    tft.fillRoundRect(x, y, w, h, r, color);
}

void drawRoundRect(int x, int y, int w, int h, int r, uint16_t color) {
    if (w <= 0 || h <= 0) return;
    r = min(r, min(w, h) / 2);
    if (r <= 0) {
        tft.drawRect(x, y, w, h, color);
        return;
    }
    tft.drawRoundRect(x, y, w, h, r, color);
}

void fillQuad(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3, uint16_t color) {
    fillTri(x0, y0, x1, y1, x2, y2, color);
    fillTri(x0, y0, x2, y2, x3, y3, color);
}

void drawThickLine(float x0, float y0, float x1, float y1, float thickness, uint16_t color) {
    float dx = x1 - x0, dy = y1 - y0;
    float len = sqrtf(dx * dx + dy * dy);
    if (len < 0.001f) return;
    float nx = -dy / len * thickness * 0.5f;
    float ny = dx / len * thickness * 0.5f;
    fillQuad(x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny, color);
    // Round caps for clean joints
    float r = thickness * 0.5f - 0.25f;
    if (r >= 0.6f) {
        tft.fillCircle(iround(x0), iround(y0), (int)lroundf(r), color);
        tft.fillCircle(iround(x1), iround(y1), (int)lroundf(r), color);
    }
}

void fillVGradientRect(int x, int y, int w, int h, uint16_t top, uint16_t bottom) {
    if (w <= 0 || h <= 0) return;
    tft.startWrite();
    for (int i = 0; i < h; i++) {
        float t = (h == 1) ? 0.0f : (float)i / (float)(h - 1);
        tft.drawFastHLine(x, y + i, w, lerp565f(top, bottom, t));
    }
    tft.endWrite();
}

void fillGradientRoundRect(int x, int y, int w, int h, int r, uint16_t cTL, uint16_t cBR) {
    if (w <= 0 || h <= 0 || w > ARK_SCREEN_W) return;
    uint16_t row[ARK_SCREEN_W];
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    const float r2 = (float)(r * r);

    tft.startWrite();
    for (int i = 0; i < h; i++) {
        int inset = 0;
        if (i < r) {
            float dy = (float)r - ((float)i + 0.5f);
            inset = (int)ceilf((float)r - sqrtf(r2 - dy * dy));
        } else if (i >= h - r) {
            float dy = (float)r - ((float)(h - 1 - i) + 0.5f);
            inset = (int)ceilf((float)r - sqrtf(r2 - dy * dy));
        }
        int x0 = x + inset;
        int len = w - 2 * inset;
        if (len <= 0) continue;
        float ty = ((float)i + 0.5f) / (float)h;
        float s = 0.5f * (ty + ((float)inset + 0.5f) / (float)w);
        float step = 0.5f / (float)w;
        for (int px = 0; px < len; px++) {
            row[px] = lerp565f(cTL, cBR, s + step * px);
        }
        tft.pushImage(x0, y + i, len, 1, row);
    }
    tft.endWrite();
}

void fillTopRoundedRect(int x, int y, int w, int h, int r, uint16_t top, uint16_t bottom) {
    if (w <= 0 || h <= 0) return;
    if (r > w / 2) r = w / 2;
    if (r > h) r = h;
    const float r2 = (float)(r * r);
    tft.startWrite();
    for (int i = 0; i < h; i++) {
        int inset = 0;
        if (i < r) {
            float dy = (float)r - ((float)i + 0.5f);
            inset = (int)ceilf((float)r - sqrtf(r2 - dy * dy));
        }
        float t = (h == 1) ? 0.0f : (float)i / (float)(h - 1);
        tft.drawFastHLine(x + inset, y + i, w - 2 * inset, lerp565f(top, bottom, t));
    }
    tft.endWrite();
}

// ---------------------------------------------------------------------------
// Text
// ---------------------------------------------------------------------------

// Loading a VLW font allocates seven tables and walks every glyph. Keep the
// current one across adjacent labels (e.g. the 45 buttons on the keyboard).
static void selectFont(const uint8_t* font) {
    static const uint8_t* current = nullptr;
    if (current == font && tft.fontLoaded) return;
    tft.loadFont(font);
    current = font;
}

void drawText(const uint8_t* font, const char* s, int x, int y, uint16_t fg, uint16_t bg, uint8_t datum) {
    if (!font || !s) return;
    if (strpbrk(s,"\xd0\xd1")) {
        int w=Ark::Text::columns(s)*6;
        Ark::Text::draw(s,x-(datum==MR_DATUM?w:datum==MC_DATUM?w/2:0),y-4,fg);
        return;
    }
    selectFont(font);
    tft.setTextDatum(datum);
    tft.setTextColor(fg, bg);
    tft.drawString(s, x, y);
}

int textWidth(const uint8_t* font, const char* s) {
    if (!font || !s) return 0;
    if (strpbrk(s,"\xd0\xd1")) return Ark::Text::columns(s)*6;
    selectFont(font);
    return tft.textWidth(s);
}

// ---------------------------------------------------------------------------
// Brand graphics
// ---------------------------------------------------------------------------

// Geometric "A": two tapered legs and a crossbar. Normalised to the unit box.
void drawArkEmblem(float x, float y, float w, float h, uint16_t color) {
    auto X = [&](float u) { return x + u * w; };
    auto Y = [&](float v) { return y + v * h; };

    // Left leg: outer (0.04,1)-(0.50,0), inner (0.50,0.40)-(0.28,1)
    fillTri(X(0.04f), Y(1.0f), X(0.50f), Y(0.0f), X(0.50f), Y(0.40f), color);
    fillTri(X(0.04f), Y(1.0f), X(0.50f), Y(0.40f), X(0.28f), Y(1.0f), color);
    // Right leg: outer (0.50,0)-(0.96,1), inner (0.72,1)-(0.50,0.40)
    fillTri(X(0.50f), Y(0.0f), X(0.96f), Y(1.0f), X(0.72f), Y(1.0f), color);
    fillTri(X(0.50f), Y(0.0f), X(0.72f), Y(1.0f), X(0.50f), Y(0.40f), color);
    // Crossbar from y=0.64 to y=0.78, spanning the outer edges
    fillQuad(X(0.2056f), Y(0.64f), X(0.7944f), Y(0.64f), X(0.8588f), Y(0.78f), X(0.1412f), Y(0.78f), color);
}

void drawArkBadge(int x, int y, int size, bool pressed) {
    uint16_t cTL = pressed ? Color::CyanLight : Color::Cyan;
    uint16_t cBR = pressed ? Color::VioletLight : Color::Violet;

    const int r = max(3, (int)lroundf(size * 0.27f));
    fillGradientRoundRect(x, y, size, size, r, cTL, cBR);

    float eh = size * 0.54f;
    float ew = eh * 1.08f;  // normalized A is 0.92 wide -> rendered ~0.50*size
    float ex = x + (size - ew) * 0.5f;
    float ey = y + (size - eh) * 0.5f - size * 0.012f;
    drawArkEmblem(ex, ey, ew, eh, Color::White);
}

void drawGearGlyph(int cx, int cy, float R, uint16_t color, uint16_t holeColor) {
    const float bodyR = 0.76f * R;
    const float rIn = 0.58f * R;
    const float rOut = 0.98f * R;
    const float hw = 0.19f * R;

    for (int k = 0; k < 8; k++) {
        float a = k * 0.78539816f + 0.39269908f;  // offset half a step
        float ca = cosf(a), sa = sinf(a);
        // radial (u) and tangential (v) unit vectors
        float ux = ca, uy = sa, vx = -sa, vy = ca;
        float x0 = cx + ux * rIn,  y0 = cy + uy * rIn;
        float x1 = cx + ux * rOut, y1 = cy + uy * rOut;
        fillQuad(x0 + vx * hw, y0 + vy * hw, x1 + vx * hw * 0.85f, y1 + vy * hw * 0.85f,
                 x1 - vx * hw * 0.85f, y1 - vy * hw * 0.85f, x0 - vx * hw, y0 - vy * hw, color);
    }
    tft.fillCircle(cx, cy, (int)lroundf(bodyR), color);
    tft.fillCircle(cx, cy, (int)lroundf(0.33f * R), holeColor);
}

}  // namespace Ark

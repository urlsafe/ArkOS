#pragma once
// Windows raster surface for the host build of ArkOS MA. GPL-2.0-or-later.
constexpr int MC_DATUM=1, ML_DATUM=2, TL_DATUM=0, TFT_BLACK=0;
class PreviewDisplay {
    int color=0xffff, size=1, datum=0;
public:
    bool fontLoaded=false;
    void init() {} void setRotation(int) {} void writecommand(int) {} void writedata(int) {}
    void setSwapBytes(bool) {} void setTextWrap(bool) {} void setBrightness(int) {}
    void unloadFont() {}
    void setTextDatum(int d) {datum=d;}
    void setTextSize(int s) {size=s;}
    void setTextColor(int fg,int = 0) {color=fg;}
    int textWidth(const char* s,int font);
    void drawString(const char* s,int x,int y,int font=1);
    void fillScreen(int c);
    void fillRect(int x,int y,int w,int h,int c);
    void fillRoundRect(int x,int y,int w,int h,int r,int c);
    void drawRoundRect(int x,int y,int w,int h,int r,int c);
    void fillCircle(int x,int y,int r,int c);
    void drawLine(int x,int y,int x2,int y2,int c);
};
void initSurface(int w,int h);

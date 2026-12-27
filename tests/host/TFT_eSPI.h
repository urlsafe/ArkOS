#pragma once
#include <cassert>
#include <map>
#include <string>
constexpr int TFT_BLACK=0, MC_DATUM=1, ML_DATUM=2, TL_DATUM=3;
struct TFT_eSPI {
    bool fontLoaded=false;
    std::map<std::pair<int,int>,std::string> labels;
    void init() {} void setRotation(int) {} void writecommand(int) {} void writedata(int) {}
    void setSwapBytes(bool) {} void setTextWrap(bool) {} void fillScreen(int) {}
    void unloadFont() {fontLoaded=false;}
    void setTextDatum(int) {} void setTextColor(int,int) {}
    void setTextSize(int) {} void setTextColor(int) {}
    int textWidth(const char* s,int) {return int(strlen(s))*8;}
    void drawString(const char* s,int x,int y,int) { labels[{x,y}]=s; }
    std::string at(int x,int y) {return labels.at({x,y});}
    void fillRect(int x,int y,int w,int h,int) {
        assert(x>=0 && y>=0 && x+w<=320 && y+h<=240);
        if (w<8) return; // ignore individual glyph corrections and thin lines
        for (auto it=labels.begin();it!=labels.end();) {
            auto [a,b]=it->first;
            if (a>=x && a<x+w && b>=y && b<y+h) it=labels.erase(it);
            else ++it;
        }
    }
    void fillRoundRect(int x,int y,int w,int h,int,int color) {fillRect(x,y,w,h,color);}
    void drawRoundRect(int,int,int,int,int,int) {}
    void fillCircle(int,int,int,int) {} void drawLine(int,int,int,int,int) {}
};

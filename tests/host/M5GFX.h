#pragma once
#include <cassert>
#include <map>
#include <string>
struct M5GFX {
    std::map<std::pair<int,int>, std::string> labels;
    int scale=1, brightness=0;
    int clears=0, pixels=0;
    void setRotation(int r) { assert(r==1); }
    void setTextWrap(bool) {}
    void setBrightness(int b) {brightness=b;}
    void setTextSize(int s) {scale=s;}
    void setTextColor(int) {}
    void drawString(const char* s, int x, int y) {
        assert(x>=0 && y>=0 && x+int(strlen(s))*6*scale<=240 && y+8*scale<=135);
        labels[{x,y}]=s;
    }
    std::string at(int x=5,int y=6) {return labels.at({x,y});}
    void fillScreen(int) {labels.clear(); ++clears; pixels+=240*135;}
    void fillRect(int x,int y,int w,int h,int) {
        assert(x>=0 && y>=0 && x+w<=240 && y+h<=135);
        pixels+=w*h;
    }
    void fillRoundRect(int x,int y,int w,int h,int,int c) {fillRect(x,y,w,h,c);}
    void fillCircle(int,int,int,int) {} void drawLine(int,int,int,int,int) {}
};

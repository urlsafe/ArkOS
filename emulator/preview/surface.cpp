// GPL-2.0-or-later. Off-screen RGB rendering, no window or display driver required.
#ifdef _WIN32
#include <windows.h>
#include "Display.h"
namespace {
HDC dc;
int width,height;
unsigned char* bits;
bool dirty;
COLORREF rgb(int v) {
    return RGB((v>>11)*255/31, ((v>>5)&63)*255/63, (v&31)*255/31);
}
void brush(int c) {
    SelectObject(dc,GetStockObject(NULL_PEN));
    SelectObject(dc,GetStockObject(DC_BRUSH));
    SetDCBrushColor(dc,rgb(c)); dirty=true;
}
void pen(int c) {
    SelectObject(dc,GetStockObject(NULL_BRUSH));
    SelectObject(dc,GetStockObject(DC_PEN));
    SetDCPenColor(dc,rgb(c)); dirty=true;
}
void fontFor(int font,int scale) {
    static HFONT fonts[6]={};
    int i=font==1 ? scale : font==2 ? 4 : 5;
    if (!fonts[i]) {
        int h=font==1 ? 10*scale : font==2 ? 15 : 25;
        fonts[i]=CreateFontA(-h, font==1 ? 6*scale : 0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,
             ANSI_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,
             DEFAULT_PITCH,font==1 ? "Consolas" : "Segoe UI");
    }
    SelectObject(dc,fonts[i]);
}
}
void initSurface(int w,int h) {
    width=w; height=h;
    dc=CreateCompatibleDC(nullptr);
    BITMAPINFO info{};
    auto& bi=info.bmiHeader;
    bi.biSize=sizeof bi; bi.biWidth=w; bi.biHeight=-h;
    bi.biPlanes=1; bi.biBitCount=32;
    HBITMAP bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,(void**)&bits,nullptr,0);
    SelectObject(dc,bitmap);
    SetBkMode(dc,TRANSPARENT);
}
extern "C" __declspec(dllexport) int preview_frame(unsigned char* dst,int capacity) {
    if (!dirty || capacity<width*height*3 || !bits) return 0;
    GdiFlush();
    for (int i=0;i<width*height;i++) {
        *dst++=bits[4*i+2]; *dst++=bits[4*i+1]; *dst++=bits[4*i];
    }
    dirty=false;
    return 1;
}
int PreviewDisplay::textWidth(const char* s,int font) {
    fontFor(font,size); SIZE extent{};
    GetTextExtentPoint32A(dc,s,int(strlen(s)),&extent);
    return extent.cx;
}
void PreviewDisplay::drawString(const char* s,int x,int y,int font) {
    fontFor(font,size); SIZE extent{};
    int n=int(strlen(s)); GetTextExtentPoint32A(dc,s,n,&extent);
    SetTextColor(dc,rgb(color));
    if (font==1) {
        // Stick labels occupy a fixed 6x8 grid, including when edited in place.
        RECT clip{x,y,x+6*size*n,y+8*size};
        ExtTextOutA(dc,x,y+(8*size-extent.cy)/2,ETO_CLIPPED,&clip,s,n,nullptr);
    } else TextOutA(dc,datum==MC_DATUM ? x-extent.cx/2 : x,y-extent.cy/2,s,n);
    dirty=true;
}
void PreviewDisplay::fillScreen(int c) {fillRect(0,0,width,height,c);}
void PreviewDisplay::fillRect(int x,int y,int w,int h,int c) {
    if (w<=0 || h<=0) return;
    brush(c); RECT box{x,y,x+w,y+h}; FillRect(dc,&box,(HBRUSH)GetStockObject(DC_BRUSH));
}
void PreviewDisplay::fillRoundRect(int x,int y,int w,int h,int r,int c) {brush(c); RoundRect(dc,x,y,x+w,y+h,2*r,2*r);}
void PreviewDisplay::drawRoundRect(int x,int y,int w,int h,int r,int c) {pen(c); RoundRect(dc,x,y,x+w,y+h,2*r,2*r);}
void PreviewDisplay::fillCircle(int x,int y,int r,int c) {brush(c); Ellipse(dc,x-r,y-r,x+r+1,y+r+1);}
void PreviewDisplay::drawLine(int x,int y,int x2,int y2,int c) {pen(c); MoveToEx(dc,x,y,nullptr); LineTo(dc,x2,y2);}
#endif

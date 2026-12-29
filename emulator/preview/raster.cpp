// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef _WIN32
#include "Display.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include "PreviewFont.h"
namespace {
int width,height;
unsigned char rgb[320*240*3];
bool dirty;
void pixel(int x,int y,int c) {
    if (x<0 || y<0 || x>=width || y>=height) return;
    auto p=rgb+(width*y+x)*3;
    p[0]=(c>>11)*255/31; p[1]=((c>>5)&63)*255/63; p[2]=(c&31)*255/31;
    dirty=true;
}
void roundBox(int x,int y,int w,int h,int r,int c,bool outline) {
    r=std::min(r,std::min(w,h)/2);
    for (int j=0;j<h;++j) for (int i=0;i<w;++i) {
        int a=std::min(i,w-1-i),b=std::min(j,h-1-j);
        int dx=std::max(0,r-a),dy=std::max(0,r-b),s=dx*dx+dy*dy;
        if (s<=r*r && (!outline || a==0 || b==0 || s>(r-1)*(r-1))) pixel(x+i,y+j,c);
    }
}
}
void initSurface(int w,int h) { width=w; height=h; }
extern "C" int preview_frame(unsigned char* dst,int cap) {
    if (!dirty || cap<width*height*3) return 0;
    memcpy(dst,rgb,width*height*3); dirty=false; return 1;
}
int PreviewDisplay::textWidth(const char* s,int font) { return int(strlen(s))*(font==1?6*size:font==2?8:13); }
void PreviewDisplay::drawString(const char* s,int x,int y,int font) {
    int w=textWidth("M",font), h=font==1?8*size:font==2?16:24;
    if (font!=1) { if (datum==MC_DATUM) x-=textWidth(s,font)/2; y-=h/2; }
    for (;*s;++s,x+=w) {
        int index=*s>=32 && *s<127?*s-32:'?'-32;
        for (int j=0;j<h;++j) for (int i=0;i<w;++i)
            if (atlas[index][j*24/h] & (1u<<(i*18/w))) pixel(x+i,y+j,color);
    }
}
void PreviewDisplay::fillScreen(int c) { fillRect(0,0,width,height,c); }
void PreviewDisplay::fillRect(int x,int y,int w,int h,int c) { for (int j=0;j<h;++j) for (int i=0;i<w;++i) pixel(x+i,y+j,c); }
void PreviewDisplay::fillRoundRect(int x,int y,int w,int h,int r,int c) { roundBox(x,y,w,h,r,c,false); }
void PreviewDisplay::drawRoundRect(int x,int y,int w,int h,int r,int c) { roundBox(x,y,w,h,r,c,true); }
void PreviewDisplay::fillCircle(int x,int y,int r,int c) { roundBox(x-r,y-r,r*2+1,r*2+1,r,c,false); }
void PreviewDisplay::drawLine(int x,int y,int u,int v,int c) {
    int n=std::max(1,std::max(abs(u-x),abs(v-y)));
    for (int i=0;i<=n;++i) pixel(x+(u-x)*i/n,y+(v-y)*i/n,c);
}
#endif

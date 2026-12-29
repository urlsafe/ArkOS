#include "ArkOS.h"
#include "Storage.h"

namespace Ark {
namespace { bool ru=false; }
bool russian() { return ru; }
void loadLanguage() {
    Records nv;
    uint8_t value=0;
    ru=false;
    if (nv.begin("arkui",true,nullptr)) {
        ru=nv.getBytesLength("lang")==1 && nv.getBytes("lang",&value,1)==1 && value==1;
        nv.end();
    }
}
bool setRussian(bool enabled) {
    Records nv;
    uint8_t value=enabled;
    if (!nv.begin("arkui",false,nullptr)) return false;
    bool ok=nv.putBytes("lang",&value,1)==1;
    nv.end();
    if (ok) ru=enabled;
    return ok;
}

namespace Text {
namespace {
// One byte per row, five bits per glyph. А..Я, а..я, Ё, ё.
constexpr uint8_t glyphs[][8]={
    {14,17,17,31,17,17,17},{31,16,16,30,17,17,30},{30,17,17,30,17,17,30},{31,16,16,16,16,16,16},
    {6,10,10,10,10,31,17},{31,16,16,30,16,16,31},{21,21,21,14,21,21,21},{14,17,1,6,1,17,14},
    {17,17,19,21,25,17,17},{10,4,17,19,21,25,17},{17,18,20,24,20,18,17},{7,9,9,9,9,9,17},
    {17,27,21,21,17,17,17},{17,17,17,31,17,17,17},{14,17,17,17,17,17,14},{31,17,17,17,17,17,17},
    {30,17,17,30,16,16,16},{14,17,16,16,16,17,14},{31,4,4,4,4,4,4},{17,17,17,15,1,17,14},
    {4,14,21,21,21,14,4},{17,17,10,4,10,17,17},{18,18,18,18,18,31,1},{17,17,17,15,1,1,1},
    {21,21,21,21,21,21,31},{21,21,21,21,21,31,1},{24,8,8,14,9,9,14},{17,17,17,29,21,21,29},
    {16,16,16,30,17,17,30},{14,17,1,7,1,17,14},{18,21,21,29,21,21,18},{15,17,17,15,5,9,17},
    {0,0,14,1,15,17,15},{3,12,16,30,17,17,14},{0,0,30,17,30,17,30},{0,0,31,16,16,16,16},
    {0,0,6,10,10,10,31,17},{0,0,14,17,31,16,14},{0,0,21,21,14,21,21},{0,0,30,1,14,1,30},
    {0,0,17,19,21,25,17},{10,4,17,19,21,25,17},{0,0,17,18,28,18,17},{0,0,7,9,9,9,17},
    {0,0,17,27,21,17,17},{0,0,17,17,31,17,17},{0,0,14,17,17,17,14},{0,0,31,17,17,17,17},
    {0,0,30,17,17,30,16,16},{0,0,14,17,16,17,14},{0,0,31,4,4,4,4},{0,0,17,17,15,1,14},
    {4,4,14,21,21,14,4,4},{0,0,17,10,4,10,17},{0,0,18,18,18,18,31,1},{0,0,17,17,15,1,1},
    {0,0,21,21,21,21,31},{0,0,21,21,21,21,31,1},{0,0,24,8,14,9,14},{0,0,17,17,29,21,29},
    {0,0,16,16,30,17,30},{0,0,14,17,7,17,14},{0,0,18,21,29,21,18},{0,0,15,17,15,9,17},
    {10,31,16,30,16,16,31},{10,0,14,17,31,16,14}
};
int next(const char*& p) {
    unsigned c=uint8_t(*p++);
    if ((c==0xd0 || c==0xd1) && (uint8_t(*p)&0xc0)==0x80) {
        unsigned cp=((c&31)<<6)|(uint8_t(*p++)&63);
        if (cp>=0x410 && cp<=0x44f) return 128+cp-0x410;
        if (cp==0x401 || cp==0x451) return cp==0x401?192:193;
    }
    return c>=32 && c<=126?int(c):'?';
}
}
int columns(const char* p) { int n=0; while (*p) { next(p); ++n; } return n; }
int bytes(const char* s,int cells) {
    const char* p=s;
    while (*p && cells-->0 && *p!='\n') next(p);
    return p-s;
}
bool extended(const char* s) {
    for (;*s;++s) if (uint8_t(*s)>126 || uint8_t(*s)<32) return true;
    return false;
}
void draw(const char* s,int x,int y,uint16_t ink,int scale,bool medium) {
    auto& d=os.display;
    const int pitch=medium?8:scale*6, dy=medium?2:scale;
    if (y<0 || y+8*dy>ARK_SCREEN_H) return;
    d.setTextColor(ink); d.setTextSize(scale);
#ifdef ARKOS_STICK
    if (!extended(s) && x>=0 && x+int(strlen(s))*pitch<=ARK_SCREEN_W) {
        d.drawString(s,x,y); d.setTextSize(1); return;
    }
#else
    if (d.fontLoaded) d.unloadFont();
    d.setTextDatum(TL_DATUM);
#endif
    for (;*s && x+pitch<=ARK_SCREEN_W;x+=pitch) {
        int code=next(s);
        if (x<0) continue;
        if (code<128) {
            char ch[]={char(code),0};
#ifdef ARKOS_STICK
            d.drawString(ch,x,y);
#else
            d.drawString(ch,x,y+(medium?3:0),1);
#endif
        } else for (int r=0;r<8;++r) {
            unsigned bits=glyphs[code-128][r];
            for (int col=0;col<5;++col) if (bits&(16>>col)) {
                int start=medium?col*7/5:col*scale;
                int end=medium?(col+1)*7/5:(col+1)*scale;
                d.fillRect(x+start,y+r*dy,end-start,dy,ink);
            }
        }
    }
    d.setTextSize(1);
}
}
}

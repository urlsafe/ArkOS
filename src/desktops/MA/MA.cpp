#ifndef ARKOS_STICK
#include <TouchDesktop.h>
#include <Controls.h>

using namespace Ark;
using namespace Apps;
namespace {
class MA final : public TouchDesktop {
public:
    const char* name() const override { return "MA"; }
    void begin() override { show(Screen::Home); }
private:
    void drawDesktop() override {
        auto& d = os.display;
        d.fillRect(0,0,320,204,Background);
        label("MA",267,29,Mint,Background,MC_DATUM,4);
        drawTime(false);
        refreshPage();
    }
    void refreshPage() override {
        auto& d = os.display;
        const char* const tiles[][3] = {{"Settings","Wi-Fi","Bluetooth"},{"Speaker","Mic","Weather"}};
        const uint16_t colors[] = {Mint,Blue,Amber};
        for (int i=0;i<3;++i) {
            const int x = 7 + i*70;
            d.fillRect(x,14,64,68,Card);
            d.fillRect(x+8,23,19,3,colors[i]);
            label(tiles[_page][i],x+32,55,White,Card);
        }
        d.fillRect(10,175,232,20,Background);
        label(_page?"02   /   Audio & weather":"01   /   System & network",12,185,Muted,Background,ML_DATUM);
        for (int i=0;i<2;++i) d.fillRect(251+29*i,183,24,4,i==_page?Mint:Highlight);
    }
    void refreshClock() override { drawTime(true); }
    void drawTime(bool erase) {
        auto& d = os.display;
        char line[48];
        if (erase) d.fillRect(218,45,102,38,Background);
        os.clock.timeStr(line,sizeof line);
        label(line,267,62,White,Background,MC_DATUM,4);
        if (erase) d.fillRect(10,100,300,61,Background);
        os.clock.dateStr(line,sizeof line);
        label(line,12,113,Blue,Background,ML_DATUM);
        os.weather.summary(line,sizeof line);
        label(line,12,141,White,Background,ML_DATUM);
    }
    void drawPanel() override {
        auto& d = os.display;
        d.fillRect(0,204,320,36,Card);
        for (int i=0;i<3;++i) d.fillRect(13,215+i*6,18,2,Mint);
        label(title(),52,222,White,Card,ML_DATUM);
        refreshPanelClock();
        // Small gear drawn with primitives, no font assets or smooth graphics.
        for (int i=-1;i<=1;++i) {
            d.drawLine(291+i,214,307+i,230,Mint);
            d.drawLine(291+i,230,307+i,214,Mint);
        }
        d.fillRect(288,220,23,4,Mint); d.fillRect(297,211,4,23,Mint);
        d.fillCircle(299,222,8,Mint); d.fillCircle(299,222,4,Card);
    }
    void refreshPanelClock() override {
        char clock[8];
        os.clock.timeStr(clock,sizeof clock);
        os.display.fillRect(220,212,56,20,Card);
        label(clock,248,222,Muted,Card);
    }
};
} // namespace
Desktop& Ark::desktop() { static MA desk; return desk; }
#endif

#ifndef ARKOS_STICK
#include <TouchDesktop.h>
#include <Controls.h>
#include <Launcher.h>

using namespace Ark;
using namespace Apps;
namespace {
class MA final : public TouchDesktop {
public:
    const char* name() const override { return "MA"; }
    void begin() override { appearance().load(); Desk::launcher.scan(); show(Screen::Home); }
private:
    uint16_t background() const {
        const uint16_t palette[]={Background,0x08cb,0x2804};
        return palette[appearance().theme];
    }
    void drawDesktop() override {
        auto& d = os.display;
        d.fillRect(0,0,320,204,background());
        label("MA",267,29,Mint,background(),MC_DATUM,4);
        for (int i=0;i<=min(2,Desk::launcher.count());++i) {
            const int x=6+70*i;
            d.fillRect(x,14,66,66,Card);
            d.fillRect(x+7,23,18,3,i?Blue:Mint);
            char name[21];
            auto caption=i?Desk::launcher.caption(i-1,true):"ArkStore";
            snprintf(name,sizeof name,"%.*s",Text::bytes(caption,10),caption);
            d.setTextDatum(TL_DATUM); d.setTextColor(White,Card);
            if (Text::extended(name)) Text::draw(name,x+3,54,White);
            else d.drawString(name,x+3,54,1);
        }
        drawTime(false);
        label(Ark::tr("Swipe down for notifications","Смахните вниз для уведомлений"),12,185,Muted,background(),ML_DATUM);
    }
    void refreshClock() override { drawTime(true); }
    void drawTime(bool erase) {
        if (!appearance().widgets) return;
        auto& d = os.display;
        char line[48];
        if (erase) d.fillRect(218,45,102,38,background());
        os.clock.timeStr(line,sizeof line);
        label(line,267,62,White,background(),MC_DATUM,4);
        if (erase) d.fillRect(10,100,300,61,background());
        os.clock.dateStr(line,sizeof line);
        label(line,12,113,Blue,background(),ML_DATUM);
        os.weather.summary(line,sizeof line);
        label(line,12,141,White,background(),ML_DATUM);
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

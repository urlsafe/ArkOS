#ifndef ARKOS_STICK
#include <Package.h>
#include <TouchDesktop.h>
#include <Controls.h>

namespace Desk {
namespace {
class Views final : public Apps::TouchDesktop {
public:
    void begin() override {}
    const char* name() const override { return active.name; }
    void open(int id) { show(Screen(int(Screen::Menu)+id)); }
    void restore() { repaint(); }
    bool home() const { return _screen==Screen::Home || _screen==Screen::Boot; }
private:
    bool hostsNotifications() const override { return false; }
    void drawDesktop() override {}
    void refreshClock() override {}
    void drawPanel() override {
        if (home()) return;
        auto& d=Ark::os.display;
        d.fillRect(0,204,320,36,Apps::Card);
        for (int i=0;i<3;++i) d.fillRect(13,215+i*6,18,2,Apps::Mint);
        Apps::label(title(),52,222,Apps::White,Apps::Card,ML_DATUM);
        char time[8]; Ark::os.clock.timeStr(time,sizeof time);
        Apps::label(time,248,222,Apps::White,Apps::Card);
        for (int i=-1;i<=1;++i) {
            d.drawLine(291+i,214,307+i,230,Apps::Mint);
            d.drawLine(291+i,230,307+i,214,Apps::Mint);
        }
        d.fillRect(288,220,23,4,Apps::Mint); d.fillRect(297,211,4,23,Apps::Mint);
        d.fillCircle(299,222,8,Apps::Mint); d.fillCircle(299,222,4,Apps::Card);
    }
};
Views views;
}
Ark::Desktop& systemApps() {return views;}
void openApp(int id) {views.open(id);}
void repaintSystemApp() {views.restore();}
bool atHome() {return views.home();}
} // namespace Desk
#endif

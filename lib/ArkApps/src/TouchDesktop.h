#pragma once
#include <ArkOS.h>
#include "Radios.h"

namespace Apps {
// Shared touch applications and navigation. Desktops own their home and panel artwork.
class TouchDesktop : public Ark::Desktop {
public:
    void onEvent(const Ark::Event& e) override;
    void tick(uint32_t now) override;
protected:
    enum class Screen { Boot, Home, Menu, Settings, Wifi, Bluetooth, Speaker, Mic, Weather, About };
    Screen _screen = Screen::Boot;
    int _page = 0;
    const char* title() const;
    void show(Screen screen);
    virtual void drawDesktop() = 0;
    virtual void refreshPage() { drawDesktop(); }
    virtual void drawPanel() = 0;
    virtual void refreshPanelClock() { drawPanel(); }
    virtual void refreshClock() = 0;
    virtual void pressIcon(int, bool) {}
private:
    Radios _radios;
    bool radio() const { return _screen == Screen::Wifi || _screen == Screen::Bluetooth; }
    void drawMenu(int previous = -1);
    void drawSettings(int changed = -1);
    void drawAudio(bool update = false);
    void meter();
    void drawWeather(bool update = false);
    void changePage();
    void tap(int x, int y);
    void cancel();
    int _x = -1, _y = -1, _group = 0, _icon = -1, _meter = -1;
    uint32_t _lastMeter = 0;
    const char* _notice = nullptr;
};
} // namespace Apps

#pragma once
#include <ArkOS.h>
#include "Radios.h"
#include "SystemUI.h"

namespace Apps {
// Shared touch applications and navigation. Desktops own their home and panel artwork.
class TouchDesktop : public Ark::Desktop {
public:
    void onEvent(const Ark::Event& e) override;
    void tick(uint32_t now) override;
    bool canPrompt() const override { return _screen==Screen::Home && !_notifications.visible() && _x<0; }
protected:
    enum class Screen { Boot, Home, Menu, Settings, Wifi, Bluetooth, Speaker, Mic, Weather, About, Appearance };
    Screen _screen = Screen::Boot;
    const char* title() const;
    void show(Screen screen);
    void repaint();
    virtual bool hostsNotifications() const { return true; }
    virtual void drawDesktop() = 0;
    virtual void drawPanel() = 0;
    virtual void refreshPanelClock() { drawPanel(); }
    virtual void refreshClock() = 0;
private:
    Radios _radios;
    Notifications _notifications;
    Screen _back = Screen::Home;
    bool radio() const { return _screen == Screen::Wifi || _screen == Screen::Bluetooth; }
    void drawSettings(int changed = -1);
    void drawAppearance();
    void drawAudio(bool update = false);
    void meter();
    void drawWeather(bool update = false);
    void tap(int x, int y);
    void cancel();
    int _x = -1, _y = -1, _meter = -1;
    uint32_t _lastMeter = 0;
    const char* _notice = nullptr;
};
} // namespace Apps

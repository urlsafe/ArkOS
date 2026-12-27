#pragma once
#include <ArkOS.h>
#include "Radios.h"

class Aurora final : public Ark::Desktop {
public:
    const char* name() const override { return "Aurora"; }
    void begin() override;
    void onEvent(const Ark::Event& event) override;
    void tick(uint32_t nowMs) override;

private:
    enum class Screen : uint8_t { Boot, Home, Settings, Wifi, Bluetooth };
    enum class Hit : uint8_t { None, ArkBtn, Gear, IconSettings, IconWifi, IconBluetooth, Close, Radio };

    // Boot
    void animateBoot(uint32_t elapsed);
    uint32_t _bootStart = 0;
    uint8_t _bootPct = 0;

    // Desktop
    void drawDesktop();
    void drawWallpaper(int rx, int ry, int rw, int rh);
    void drawDesktopIcons();
    void drawDesktopCell(int idx, bool pressed);
    void drawIconTile(int idx, int x, int y, bool pressed);
    void drawClockWidget(bool refresh = false);
    void drawHint();

    // Bottom panel
    void drawPanel();
    void drawPanelArkBtn();
    void drawPanelTask();
    void drawPanelClock();
    void drawPanelGear();

    // Applications
    void show(Screen screen);
    Radios _radios;
    void drawSettingsWindow();
    void drawSettingsCloseButton(bool pressed);

    // Toast
    void showToast(const char* msg, uint32_t ms = 1700);
    void hideToast();

    // Input
    Hit hitTest(int16_t x, int16_t y) const;
    void onPress(int16_t x, int16_t y);
    void onTap(int16_t x, int16_t y);
    void clearPressedVisual();

    Screen _screen = Screen::Boot;
    Hit _pressed = Hit::None;
    bool _arkPressed = false;
    bool _gearPressed = false;

    bool _toastActive = false;
    uint32_t _toastUntil = 0;
};

#pragma once
#include <ArkOS.h>
#include <TouchDesktop.h>

class Aurora final : public Apps::TouchDesktop {
public:
    const char* name() const override { return "Aurora"; }
    void begin() override;
    void onEvent(const Ark::Event& event) override;
    void tick(uint32_t nowMs) override;

private:
    // Boot
    void animateBoot(uint32_t elapsed);
    uint32_t _bootStart = 0;
    uint8_t _bootPct = 0;

    // Desktop
    void drawDesktop() override;
    void refreshPage() override;
    void refreshClock() override { drawClockWidget(true); }
    void pressIcon(int i, bool down) override { drawDesktopCell(i,down); }
    void drawWallpaper(int rx, int ry, int rw, int rh);
    void drawDesktopIcons();
    void drawDesktopCell(int idx, bool pressed);
    void drawIconTile(int idx, int x, int y, bool pressed);
    void drawClockWidget(bool refresh = false);
    void drawHint();

    // Bottom panel
    void drawPanel() override;
    void refreshPanelClock() override;
    void drawPanelArkBtn();
    void drawPanelTask();
    void drawPanelClock();
    void drawPanelGear();

};

#pragma once
#include <ArkOS.h>

namespace Apps {
// Touch and button desktops expose the same live system information.
class Notifications {
public:
    static bool gesture(const Ark::Event& e) { return e.type == Ark::EventType::SwipeDown && e.y >= 0 && e.y < 28; }
    bool visible() const { return _visible; }
    void open();
    void close() { _visible = false; _pressed = false; }
    // True means the overlay was closed and the underlying view needs a repaint.
    bool event(const Ark::Event& e);
private:
    void draw();
    bool _visible = false, _pressed = false;
};

struct PreferencesUI {
    uint8_t theme = 0, light = 4;
    bool widgets = true;
    void load();
    bool save() const;
    void applyLight() const;
    const char* themeName() const;
    unsigned brightnessPercent() const { return (light+1)*20; }
};
PreferencesUI& appearance();
}

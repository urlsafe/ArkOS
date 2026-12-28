#pragma once
#include <ArkOS.h>

// Only view state lives here. Both radios keep running when the app is closed.
class Radios {
public:
    void open(bool wifi);
    void close();
    void press(int x, int y);
    void unpress();
    void tap(int x, int y);
    void refresh(Ark::EventType type);
    void redraw();
private:
    enum class Page { Wifi, Bluetooth, Networks, Ssid, Password };
    bool _picked=false;
    int _first=0;
    void networks(bool rescan=false);
    Page _page = Page::Wifi;
    char _ssid[33] = {};
    char _password[65] = {};
    bool _caps = false, _symbols = false;
    int _keyX = 0, _keyY = 0;
    bool _highlight = false;
    const char* _notice = nullptr;

    void drawStatus();
    void drawField(bool heading = false);
    void drawKeyboard(const char* previous = nullptr);
    void highlight(uint16_t color);
    void key(int x, int y);
    const char* keys() const;
};

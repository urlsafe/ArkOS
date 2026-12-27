#pragma once
#include <ArkOS.h>

// Only view state lives here. Both radios keep running when the app is closed.
class Radios {
public:
    void open(bool wifi);
    void close();
    void tap(int x, int y);
    void refresh(Ark::EventType type);
private:
    enum class Page { Wifi, Bluetooth, Ssid, Password };
    Page _page = Page::Wifi;
    char _ssid[33] = {};
    char _password[65] = {};
    bool _caps = false, _symbols = false;
    const char* _notice = nullptr;

    void drawStatus();
    void drawField();
    void drawKeyboard();
    void key(int x, int y);
    const char* keys() const;
};

// GPL-2.0-or-later. Drive the firmware's C++ event loop through inert host adapters.
#include <ArkOS.h>
#include <WiFi.h>
#include <ping/ping_sock.h>
#ifdef ARKOS_STICK
#include <M5Unified.h>
#else
#include <internal/Touch.h>
static TouchEvent event=TouchEvent::None;
static int16_t tx,ty;
void ArkTouch::begin() {}
TouchEvent ArkTouch::poll(int16_t& x,int16_t& y) {
    x=tx; y=ty;
    auto previous=event; event=TouchEvent::None; return previous;
}
#endif
using namespace Ark;
extern "C" __declspec(dllexport) void preview_begin() {
    initSurface(ARK_SCREEN_W,ARK_SCREEN_H);
    os.begin(desktop());
}
extern "C" __declspec(dllexport) int preview_input(int op,int x,int y,uint32_t now) {
    ms=now;
#ifdef ARKOS_STICK
    M5.BtnA.click=op==1; M5.BtnB.click=op==2;
    M5.BtnA.hold=op==3; M5.BtnB.hold=op==4;
#else
    home=op==3;
    tx=x; ty=y;
    if (op==5) event=TouchEvent::Down;
    if (op==6) event=TouchEvent::Tap;
    if (op==7) event=TouchEvent::Release;
    if (op==8) event=TouchEvent::SwipeLeft;
    if (op==9) event=TouchEvent::SwipeRight;
#endif
    if (os.wifi.state()==WifiState::Connecting) WiFi.link=WL_CONNECTED;
    if (sessions) cb.on_ping_end(&cb,nullptr);
    if (queuedTask) queuedTask(nullptr);
    os.loop();
    return os.wifi.connected() | (os.bluetooth.enabled()<<1) | (os.audio.listening()<<2);
}

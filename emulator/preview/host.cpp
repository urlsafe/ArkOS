// GPL-2.0-or-later. Drive the firmware's C++ event loop through inert host adapters.
#include <ArkOS.h>
#include <WiFi.h>
#include <ping/ping_sock.h>
#include <esp_http_client.h>
#include <mbedtls/sha256.h>
#include <Launcher.h>
#ifdef ARKOS_INSTALLER
#include <Recovery.h>
#include <Preferences.h>
#endif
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
#ifdef _WIN32
#define EXPORT extern "C" __declspec(dllexport)
#else
#define EXPORT extern "C" __attribute__((visibility("default")))
#endif
// Simulate the two HTTP responses. The normal launcher still validates and runs the Lua source.
EXPORT void preview_catalog(const char* index,const char* body,const char* hash) {
    shopIndex=index;
    expectedBody=shopFile=body;
    expectedDigest=hash;
}
EXPORT void preview_begin() {
    initSurface(ARK_SCREEN_W,ARK_SCREEN_H);
#ifdef ARKOS_INSTALLER
    savedBlob=easywave;
#endif
    os.begin(desktop());
#ifdef ARKOS_INSTALLER
    ms=1700; os.loop();
#endif
}
EXPORT int preview_input(int op,int x,int y,uint32_t now) {
    ms=now;
#ifdef ARKOS_INSTALLER
    ms+=1700;
#endif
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
    if (op==10) event=TouchEvent::SwipeDown;
    if (op==11) event=TouchEvent::SwipeUp;
#endif
    if (os.wifi.state()==WifiState::Connecting) WiFi.link=WL_CONNECTED;
    if (sessions) cb.on_ping_end(&cb,nullptr);
    if (queuedTask) queuedTask(taskArg);
    os.loop();
    return os.wifi.connected() | (os.bluetooth.enabled()<<1) | (os.audio.listening()<<2) |
           ((Desk::launcher.count()>0)<<3);
}

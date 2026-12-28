#include "SystemUI.h"
#include <Preferences.h>
#ifndef ARKOS_STICK
#include "Controls.h"
#endif

namespace Apps {
using namespace Ark;

void Notifications::open() { _visible = true; _pressed = false; draw(); Serial.println("[ui] Notifications"); }

bool Notifications::event(const Event& e) {
    if (e.type == EventType::Home || e.type == EventType::SwipeUp || e.type == EventType::Select ||
        (e.type == EventType::Tap && _pressed)) {
        close(); return true;
    }
    if (e.type == EventType::Down) _pressed = e.x >= 276 && e.y < 39;
    if (e.type == EventType::Tap || e.type == EventType::Cancel || e.type == EventType::SwipeRight ||
        e.type == EventType::SwipeLeft || e.type == EventType::SwipeDown) _pressed = false;
    if (e.type == EventType::Minute || e.type == EventType::WeatherChanged || e.type == EventType::WifiChanged ||
        e.type == EventType::BluetoothChanged) draw();
    return false;
}

void Notifications::draw() {
    char clock[8], weather[48];
    os.clock.timeStr(clock,sizeof clock);
    os.weather.summary(weather,sizeof weather);
    const char* net = os.wifi.connected() ? "Wi-Fi connected" :
                      os.wifi.state() == WifiState::Connecting ? "Wi-Fi connecting" : "Wi-Fi offline";
    const char* bt = os.bluetooth.connected() ? "Bluetooth connected" :
                     os.bluetooth.enabled() ? "Bluetooth listening" : "Bluetooth off";
#ifdef ARKOS_STICK
    auto& d=os.display;
    d.fillScreen(0x0884);
    d.setTextSize(1); d.setTextColor(0xffff);
    d.drawString("Notifications",8,8); d.drawString(clock,199,8);
    d.drawString(net,8,36); d.drawString(bt,8,55); d.drawString(weather,8,74);
    d.drawString("A: close   Hold A: back",8,118);
#else
    os.display.fillRect(0,204,320,36,Background);
    header("Notifications");
    label(clock,16,68,Mint,Background,ML_DATUM,4);
    os.display.fillRoundRect(10,89,300,102,10,Card);
    label(net,24,108,White,Card,ML_DATUM);
    label(bt,24,139,White,Card,ML_DATUM);
    label(weather,24,170,White,Card,ML_DATUM);
    label("Swipe up to close",160,221,Muted);
#endif
}

PreferencesUI& appearance() { static PreferencesUI ui; return ui; }

void PreferencesUI::load() {
    *this = PreferencesUI{};
    Preferences nv;
    uint8_t data[3]{};
    if (nv.begin("arkui",true,nullptr)) {
        if (nv.getBytesLength("look") == sizeof data && nv.getBytes("look",data,sizeof data) == sizeof data &&
            data[0] < 3 && data[1] < 5 && data[2] < 2) {
            theme=data[0]; light=data[1]; widgets=data[2];
        }
        nv.end();
    }
    applyLight();
}

bool PreferencesUI::save() const {
    Preferences nv;
    const uint8_t data[]={theme,light,uint8_t(widgets)};
    if (!nv.begin("arkui",false,nullptr)) return false;
    const bool ok=nv.putBytes("look",data,sizeof data)==sizeof data;
    nv.end();
    return ok;
}

void PreferencesUI::applyLight() const { os.setBrightness((light+1)*51); }

const char* PreferencesUI::themeName() const {
    const char* const names[]={"Aurora", "Midnight", "Ember"};
    return names[theme];
}
}

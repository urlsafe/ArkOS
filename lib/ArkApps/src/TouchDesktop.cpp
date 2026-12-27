#ifndef ARKOS_STICK
#include "TouchDesktop.h"
#include "Controls.h"
#ifdef ARKOS_INSTALLER
namespace Desk { void openInstaller(); }
#endif

using namespace Ark;
namespace Apps {
namespace {
const char* const names[] = {"Boot", "Home", "Apps", "Settings", "Wi-Fi", "Bluetooth", "Speaker",
                              "Microphone", "Weather", "About"};
const char* const groups[] = {"Network", "Audio", "System"};
constexpr uint16_t accents[] = {Mint, Blue, Amber, 0xe47c};
}

const char* TouchDesktop::title() const { return names[int(_screen)]; }

void TouchDesktop::drawMenu(int previous) {
    if (previous < 0) header("Apps");
    const char* const choices[][2] = {{"Wi-Fi", "Bluetooth"}, {"Speaker", "Microphone"}, {"Weather", "Settings"}};
    for (int i=0; i<3; ++i) {
        if (previous >= 0 && previous != i && _group != i) continue;
        const int y = 43 + i*50;
        button(9,y,105,48,groups[i],_group==i);
        if (_group==i) os.display.fillRoundRect(12,y+11,4,26,2,Mint);
    }
    for (int i=0; i<2; ++i) {
        const int y = 45+i*75;
        os.display.fillRoundRect(124,y,185,69,10,Card);
        os.display.fillCircle(143,y+34,4,accents[_group]);
        label(choices[_group][i],157,y+34,White,Card,ML_DATUM);
        label(">",289,y+34,Muted,Card);
    }
}

void TouchDesktop::drawSettings(int changed) {
    if (changed < 0) header("Settings");
    auto& d = os.display;
    char volume[16];
    snprintf(volume,sizeof volume,"Volume  %u%%",os.audio.volume());
    const char* const status[] = {os.wifi.connected()? "Connected" :
        os.wifi.state()==WifiState::Connecting ? "Connecting" : "Offline",
        os.bluetooth.connected()? "Connected" : os.bluetooth.enabled()?"Listening":"Off", volume,
        os.audio.listening()?"Active":"Off"};
    for (int i=0; i<4; ++i) {
        if (changed >= 0 && i != changed) continue;
        const int x = 10 + i%2*154, y = 44 + i/2*61;
        d.fillRoundRect(x,y,146,55,9,Card);
        d.fillRoundRect(x+10,y+11,4,33,2,accents[i]);
        label(names[int(Screen::Wifi)+i],x+24,y+16,White,Card,ML_DATUM);
        label(status[i],x+24,y+37,Muted,Card,ML_DATUM);
    }
    if (changed < 0) {
#ifdef ARKOS_INSTALLER
        button(8,165,152,37,"About ArkOS");
        button(160,165,152,37,"Desktops   >",true);
#else
        button(8,165,304,37,"About ArkOS   >");
#endif
    }
}

void TouchDesktop::meter() {
    int value = os.audio.level();
    if (value == _meter) return;
    _meter = value;
    auto& d = os.display;
    d.fillRect(34,103,252,14,Highlight);
    if (value) d.fillRect(34,103,252*value/100,14,value > 90 ? Amber : Mint);
}

void TouchDesktop::drawAudio(bool update) {
    const bool mic = _screen == Screen::Mic;
    auto& audio = os.audio;
    if (!update) {
        header(title());
        os.display.fillRoundRect(14,45,292,93,10,Card);
        label(mic ? audio.inputName() : audio.outputName(),160,61,Muted,Card);
    } else {
        os.display.fillRect(34,74,252,mic ? 24 : 56,Card);
    }
    if (mic) {
        label(_notice ? _notice : audio.listening() ? "Live input" : "Microphone off",160,85,Mint,Card);
        _meter = -1;
        meter();
        button(12,148,296,44,audio.listening()?"Stop":"Start meter",true);
    } else {
        char value[24];
        snprintf(value,sizeof value,"Volume   %u%%",audio.volume());
        label(value,160,91,White,Card,MC_DATUM,4);
        label(_notice ? _notice : "Test tone: 880 Hz",160,121,Mint,Card);
        if (update) return;
        button(12,148,80,44,"-");
        button(92,148,136,44,"Test",true);
        button(228,148,80,44,"+");
    }
}

void TouchDesktop::drawWeather(bool update) {
    if (update) os.display.fillRect(0,53,320,76,Background);
    else header("Weather");
    char text[52];
    os.weather.summary(text,sizeof text);
    label(text,160,65,Mint);
    char clock[8];
    os.clock.timeStr(clock,sizeof clock);
    const int minutes = os.clock.offsetSeconds()/60;
    snprintf(text,sizeof text,"%s   %s   UTC%c%02d:%02d",clock,os.clock.synced()?"NTP":"Build time",
             minutes<0?'-':'+',abs(minutes)/60,abs(minutes)%60);
    label(text,160,92);
    label(os.weather.valid()?os.weather.status():"Weather by Open-Meteo",160,118,Muted);
    button(12,148,296,44,os.wifi.connected()?"Refresh":"Wi-Fi",true);
}

void TouchDesktop::show(Screen screen) {
    if (_screen == Screen::Mic) os.audio.monitor(false);
    if (radio()) _radios.close();
    _screen = screen;
    _notice = nullptr;
    _x = _icon = -1;
    drawPanel();
    switch (_screen) {
        case Screen::Menu: drawMenu(); break;
        case Screen::Settings: drawSettings(); break;
        case Screen::About:
            header("About ArkOS");
            os.display.fillRoundRect(14,49,292,132,12,Card);
            label("This is test!",160,91,White,Card,MC_DATUM,4);
            label("ArkOS " ARKOS_VERSION,160,129,Mint,Card);
            label(name(),160,154,Muted,Card);
            break;
        case Screen::Weather: drawWeather(); break;
        case Screen::Mic: case Screen::Speaker: drawAudio(); break;
        case Screen::Wifi: case Screen::Bluetooth: _radios.open(screen==Screen::Wifi); break;
        case Screen::Home: drawDesktop(); break;
        default: break;
    }
    Serial.printf("[ui] %s\n",screen==Screen::Home ? "home" : title());
}

void TouchDesktop::changePage() {
    _page ^= 1;
    refreshPage();
    _icon = -1;
}

void TouchDesktop::tap(int x, int y) {
    if (y >= 204) {
        if (x < 45) show(_screen==Screen::Menu ? Screen::Home : Screen::Menu);
        else if (x >= 278) show(_screen==Screen::Settings ? Screen::Home : Screen::Settings);
        else show(Screen::Home);
        return;
    }
    if (_screen == Screen::Home) {
        if (x >= 4 && x < 214 && y >= 10 && y <= 89) {
            const Screen pages[][3] = {{Screen::Settings,Screen::Wifi,Screen::Bluetooth},
                                       {Screen::Speaker,Screen::Mic,Screen::Weather}};
            show(pages[_page][(x-4)/70]);
        } else if (y >= 170) {
            changePage();
            Serial.println("[ui] home");
        } else if (x >= 214 || y >= 90) show(Screen::Weather);
        return;
    }
    if (y < 39 && x >= 276) { show(_screen==Screen::About?Screen::Settings:Screen::Home); return; }
    if (radio()) { _radios.tap(x,y); return; }
    if (_screen == Screen::Menu && y >= 43 && y < 193) {
        if (x < 120) {
            const int previous = _group;
            _group = (y-43)/50;
            if (previous != _group) drawMenu(previous);
        }
        else {
            const Screen apps[][2] = {{Screen::Wifi,Screen::Bluetooth},{Screen::Speaker,Screen::Mic},
                                      {Screen::Weather,Screen::Settings}};
            show(apps[_group][(y-43)/75]);
        }
    } else if (_screen==Screen::Settings && y >= 42) {
        if (y >= 165) {
#ifdef ARKOS_INSTALLER
            if (x>=160) { Desk::openInstaller(); return; }
#endif
            show(Screen::About);
        }
        else show(Screen(int(Screen::Wifi) + (x>=160) + (y>=102 ? 2:0)));
    } else if (y >= 148 && y < 192 && x>=12 && x<308) {
        if (_screen==Screen::Speaker) {
            _notice = nullptr;
            if (x < 92 || x >= 228) os.audio.setVolume(int(os.audio.volume()) + (x < 92 ? -10 : 10));
            else _notice = os.audio.beep() ? "Tone sent" : "Muted or unavailable";
            drawAudio(true);
        } else if (_screen==Screen::Mic) {
            _notice = os.audio.monitor(!os.audio.listening()) ? nullptr : "Mic unavailable";
            drawAudio(true);
        } else if (_screen==Screen::Weather) {
            if (os.wifi.connected()) os.weather.refresh();
            else show(Screen::Wifi);
        }
    }
}

void TouchDesktop::cancel() {
    if (radio()) _radios.unpress();
    if (_icon != -1) pressIcon(_icon,false);
    _x = _icon = -1;
}

void TouchDesktop::onEvent(const Event& e) {
    switch (e.type) {
        case EventType::Down:
            _x = e.x; _y = e.y;
            if (radio()) _radios.press(_x,_y);
            else if (_screen==Screen::Home && _x>=4 && _x<214 && _y>=10 && _y<=89) {
                _icon = (_x-4)/70;
                pressIcon(_icon,true);
            }
            break;
        case EventType::Tap:
            if (_x >= 0) {
                if (radio()) _radios.unpress();
                tap(_x,_y);
                _x = _icon = -1;
            }
            break;
        case EventType::SwipeLeft: case EventType::SwipeRight:
            if (_screen==Screen::Home && _x>=0 && _y<204) {
                changePage();
                Serial.printf("[ui] page %d\n",_page+1);
                _x = _icon = -1;
            } else cancel(); // a drag on the keyboard must not navigate
            break;
        case EventType::Cancel: cancel(); break;
        case EventType::Home: _page = 0; show(Screen::Home); break;
        case EventType::Minute: case EventType::WeatherChanged:
            if (_screen==Screen::Home) refreshClock();
            if (_screen==Screen::Weather) drawWeather(true);
            refreshPanelClock();
            break;
        case EventType::WifiChanged: case EventType::BluetoothChanged: case EventType::PingFinished:
            if (radio()) _radios.refresh(e.type);
            if (_screen==Screen::Settings && e.type!=EventType::PingFinished)
                drawSettings(e.type==EventType::WifiChanged ? 0 : 1);
            if (_screen==Screen::Weather && e.type==EventType::WifiChanged) drawWeather(true);
            break;
        default: break;
    }
}

void TouchDesktop::tick(uint32_t now) {
    if (_screen!=Screen::Mic || now-_lastMeter < 100) return;
    _lastMeter = now;
    meter();
}
} // namespace Apps
#endif

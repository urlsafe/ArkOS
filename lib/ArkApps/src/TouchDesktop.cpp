#ifndef ARKOS_STICK
#include "TouchDesktop.h"
#include "Controls.h"
#include "Launcher.h"
#include "RunRun.h"
#ifdef ARKOS_INSTALLER
namespace Desk { void openInstaller(); }
#endif

using namespace Ark;
namespace Apps {
namespace {
const char* const names[] = {"Boot", "Home", "Apps", "Settings", "Wi-Fi", "Bluetooth", "Speaker",
                              "Microphone", "Time & weather", "About", "Appearance"};
constexpr uint16_t accents[] = {Mint, Blue, Amber, 0xe47c};
}

const char* TouchDesktop::title() const {
    static const char* const ru[]={"Загрузка","Главная","Приложения","Настройки","Wi-Fi","Bluetooth","Динамик",
                                  "Микрофон","Время и погода","О системе","Оформление"};
    return (russian()?ru:names)[int(_screen)];
}

void TouchDesktop::drawSettings(int changed) {
    if (changed < 0) {
        header(Ark::tr("Settings","Настройки"));
        button(160,2,112,36,Ark::tr("Tools","Сервис"),true);
    }
    auto& d = os.display;
    char volume[32];
    snprintf(volume,sizeof volume,Ark::tr("Volume  %u%%","Громкость %u%%"),os.audio.volume());
    const char* const status[] = {os.wifi.connected()? Ark::tr("Connected","Подключено") :
        os.wifi.state()==WifiState::Connecting ? Ark::tr("Connecting","Подключение") : Ark::tr("Offline","Без сети"),
        os.bluetooth.connected()? Ark::tr("Connected","Подключено") : os.bluetooth.enabled()?Ark::tr("Listening","Ожидание"):Ark::tr("Off","Выкл."), volume,
        os.audio.listening()?Ark::tr("Active","Включён"):Ark::tr("Off","Выкл.")};
    for (int i=0; i<4; ++i) {
        if (changed >= 0 && i != changed) continue;
        const int x = 10 + i%2*154, y = 42 + i/2*43;
        d.fillRoundRect(x,y,146,39,7,Card);
        d.fillRoundRect(x+9,y+8,3,23,1,accents[i]);
        const char* const audio[]={"Динамик","Микрофон"};
        label(russian() && i>=2?audio[i-2]:names[int(Screen::Wifi)+i],x+20,y+11,White,Card,ML_DATUM);
        label(os.enabled(Feature(i))?status[i]:Ark::tr("Disabled","Отключено"),x+20,y+27,Muted,Card,ML_DATUM);
    }
    if (changed < 0) {
        button(8,128,152,34,Ark::tr("Time & weather","Время и погода"));
        button(160,128,152,34,Ark::tr("Appearance","Оформление"));
#ifdef ARKOS_INSTALLER
        button(8,164,152,36,Ark::tr("About ArkOS","Об ArkOS"));
        button(160,164,152,36,Ark::tr("Desktops   >","Оболочки   >"),true);
#else
        button(8,164,304,36,Ark::tr("About ArkOS   >","Об ArkOS   >"));
#endif
    }
}

void TouchDesktop::drawAppearance() {
    header(Ark::tr("Appearance","Оформление"));
    auto& look = appearance();
    char row[36];
    snprintf(row,sizeof row,Ark::tr("Theme: %s","Тема: %s"),look.themeName());
    button(10,44,184,44,row);
    button(194,44,116,44,russian()?"Язык: RUS":"Language: ENG",true);
    snprintf(row,sizeof row,Ark::tr("Brightness: %u%%","Яркость: %u%%"),look.brightnessPercent());
    button(10,96,60,44,"-");
    label(row,160,118);
    button(250,96,60,44,"+");
    button(10,148,300,44,look.widgets?Ark::tr("Home widgets: On","Виджеты: вкл."):Ark::tr("Home widgets: Off","Виджеты: выкл."));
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
        label(_notice ? _notice : audio.listening() ? Ark::tr("Live input","Уровень сигнала") : Ark::tr("Microphone off","Микрофон выключен"),160,85,Mint,Card);
        _meter = -1;
        meter();
        button(12,148,296,44,audio.listening()?Ark::tr("Stop","Стоп"):Ark::tr("Start meter","Измерить уровень"),true);
    } else {
        char value[32];
        snprintf(value,sizeof value,Ark::tr("Volume   %u%%","Громкость %u%%"),audio.volume());
        label(value,160,91,White,Card,MC_DATUM,4);
        label(_notice ? _notice : Ark::tr("Test tone: 880 Hz","Тестовый сигнал: 880 Гц"),160,121,Mint,Card);
        if (update) return;
        button(12,148,80,44,"-");
        button(92,148,136,44,Ark::tr("Test","Тест"),true);
        button(228,148,80,44,"+");
    }
}

void TouchDesktop::drawWeather(bool update) {
    if (update) os.display.fillRect(0,48,320,90,Background);
    else header(title());
    char text[52];
    os.weather.summary(text,sizeof text);
    label(text,160,65,Mint);
    char clock[8];
    os.clock.timeStr(clock,sizeof clock);
    const int minutes = os.clock.offsetSeconds()/60;
    snprintf(text,sizeof text,"%s   %s   UTC%c%02d:%02d",clock,os.clock.synced()?"NTP":Ark::tr("Build time","Сборка"),
             minutes<0?'-':'+',abs(minutes)/60,abs(minutes)%60);
    label(text,160,92);
    os.clock.dateStr(text,sizeof text);
    label(text,160,113);
    label(os.weather.valid()?os.weather.status():Ark::tr("Weather by Open-Meteo","Погода: Open-Meteo"),160,132,Muted);
    button(12,148,296,44,os.wifi.connected()?Ark::tr("Refresh","Обновить"):"Wi-Fi",true);
}

void TouchDesktop::show(Screen screen) {
    if ((_screen==Screen::Settings || _screen==Screen::Weather) && screen>=Screen::Wifi && screen<=Screen::Weather &&
        Desk::redirect(Feature(int(screen)-int(Screen::Wifi)))) return;
    if (_screen == Screen::Mic) os.audio.monitor(false);
    if (radio()) _radios.close();
    _back = screen<Screen::Wifi ? Screen::Home :
        screen==Screen::Wifi && _screen==Screen::Weather ? Screen::Weather : Screen::Settings;
    _screen = screen;
    _notice = nullptr;
    _x = -1;
    if (radio()) {
        drawPanel();
        _radios.open(screen==Screen::Wifi);
    } else repaint();
    Serial.printf("[ui] %s\n",screen==Screen::Home ? "home" : names[int(screen)]);
}

void TouchDesktop::repaint() {
    drawPanel();
    switch (_screen) {
        case Screen::Menu: Desk::launcher.menu(); break;
        case Screen::Settings: drawSettings(); break;
        case Screen::About:
            header(Ark::tr("About ArkOS","Об ArkOS"));
            os.display.fillRoundRect(14,49,292,132,12,Card);
            label(Ark::tr("This is test!","Тестовая версия"),160,91,White,Card,MC_DATUM,4);
            label("ArkOS " ARKOS_VERSION,160,129,Mint,Card);
            label(name(),160,154,Muted,Card);
            break;
        case Screen::Weather: drawWeather(); break;
        case Screen::Appearance: drawAppearance(); break;
        case Screen::Mic: case Screen::Speaker: drawAudio(); break;
        case Screen::Wifi: case Screen::Bluetooth: _radios.redraw(); break;
        case Screen::Home: drawDesktop(); break;
        default: break;
    }
}

void TouchDesktop::tap(int x, int y) {
    if (y >= 204) {
        if (x < 45) show(_screen==Screen::Menu ? Screen::Home : Screen::Menu);
        else if (x >= 278) show(_screen==Screen::Settings ? Screen::Home : Screen::Settings);
        else show(Screen::Home);
        return;
    }
    if (_screen == Screen::Home) {
        if (x>=4 && x<214 && y>=12 && y<89) {
            int i=(x-4)/70;
            if (!i) Desk::launcher.shop();
            else if (Desk::launcher.name(i-1)) Desk::launcher.launch(i-1);
        }
        return;
    }
    if (y < 39 && x >= 276) { show(_back); return; }
    if (_screen==Screen::Settings && y<39 && x>=160) { Desk::launcher.tools(); return; }
    if (radio()) { _radios.tap(x,y); return; }
    if (_screen==Screen::Settings && y >= 42 && y < 200) {
        if (y >= 164) {
#ifdef ARKOS_INSTALLER
            if (x>=160) { Desk::openInstaller(); return; }
#endif
            show(Screen::About);
        }
        else if (y >= 128) show(x<160 ? Screen::Weather : Screen::Appearance);
        else show(Screen(int(Screen::Wifi) + (x>=160) + (y>=85 ? 2:0)));
    } else if (_screen==Screen::Appearance) {
        auto& look=appearance();
        if (y>=44 && y<88 && x>=194) {
            if (setRussian(!russian())) repaint();
            else label(Ark::tr("Could not save","Ошибка сохранения"),160,196,Amber);
            return;
        }
        if (y>=44 && y<88) look.theme=(look.theme+1)%3;
        else if (y>=96 && y<140 && (x<70 || x>=250)) {
            look.light=constrain(int(look.light)+(x<70?-1:1),0,4); look.applyLight();
        } else if (y>=148 && y<192) look.widgets=!look.widgets;
        else return;
        drawAppearance();
        if (!look.save()) label(Ark::tr("Could not save","Ошибка сохранения"),160,196,Amber);
    } else if (y >= 148 && y < 192 && x>=12 && x<308) {
        if (_screen==Screen::Speaker) {
            _notice = nullptr;
            if (x < 92 || x >= 228) os.audio.setVolume(int(os.audio.volume()) + (x < 92 ? -10 : 10));
            else _notice = os.audio.beep() ? Ark::tr("Tone sent","Сигнал отправлен") : Ark::tr("Muted or unavailable","Звук выключен или недоступен");
            drawAudio(true);
        } else if (_screen==Screen::Mic) {
            _notice = os.audio.monitor(!os.audio.listening()) ? nullptr : Ark::tr("Mic unavailable","Микрофон недоступен");
            drawAudio(true);
        } else if (_screen==Screen::Weather) {
            if (os.wifi.connected()) os.weather.refresh();
            else show(Screen::Wifi);
        }
    }
}

void TouchDesktop::cancel() {
    if (radio()) _radios.unpress();
    _x = -1;
}

void TouchDesktop::onEvent(const Event& e) {
    if (_notifications.visible()) {
        if (_notifications.event(e)) {
            if (Desk::launcher.active()) Desk::launcher.repaint();
            else repaint();
        }
        return;
    }
    if (hostsNotifications() && Notifications::gesture(e)) {
        cancel();
        if (Desk::launcher.active()) Desk::launcher.event({EventType::Cancel,e.x,e.y});
        _notifications.open(); return;
    }
    if (Desk::launcher.active()) {
        Desk::launcher.event(e);
        if (!Desk::launcher.active()) show(Screen::Home);
        return;
    }
    switch (e.type) {
        case EventType::Down:
            _x = e.x; _y = e.y;
            if (radio()) _radios.press(_x,_y);
            break;
        case EventType::Tap:
            if (_x >= 0) {
                if (radio()) _radios.unpress();
                tap(_x,_y);
                _x = -1;
            }
            break;
        case EventType::SwipeLeft: case EventType::SwipeRight:
        case EventType::Cancel: case EventType::SwipeDown: case EventType::SwipeUp: cancel(); break;
        case EventType::Home: show(Screen::Home); break;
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
    if (_notifications.visible()) return;
    if (Desk::launcher.active()) {
        Desk::launcher.tick(now);
        if (!Desk::launcher.active()) show(Screen::Home);
        return;
    }
    if (_screen!=Screen::Mic || now-_lastMeter < 100) return;
    _lastMeter = now;
    meter();
}
} // namespace Apps
#endif

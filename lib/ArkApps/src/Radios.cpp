#ifndef ARKOS_STICK
#include "Radios.h"
#include "ArkKeyboard.h"
#include "Controls.h"

using namespace Ark;
using namespace Apps;

namespace {
constexpr int KeyY = 40, KeySize = 32;

// In TFT_eSPI font 2, ASCII 0x60 is a degree sign. Preserve the character
// entered on the keyboard and correct only its glyph on the LCD.
void grave(int x, int y, uint16_t bg) {
    auto& d = os.display;
    d.fillRect(x,y-8,5,16,bg);
    d.drawLine(x,y-6,x+3,y-3,White);
    d.drawLine(x+1,y-6,x+4,y-3,White);
}
}  // namespace

void Radios::open(bool wifi) {
    _page = wifi ? Page::Wifi : Page::Bluetooth;
    _notice = nullptr;
    drawStatus();
}

void Radios::close() {
    _highlight = false;
    memset(_password, 0, sizeof _password);
    memset(_ssid, 0, sizeof _ssid);
}

void Radios::redraw() {
    if (_page == Page::Ssid || _page == Page::Password) drawKeyboard();
    else if (_page==Page::Networks) networks();
    else drawStatus();
}

void Radios::refresh(EventType type) {
    if (_page==Page::Networks && type==EventType::WifiChanged) networks();
    if ((_page == Page::Wifi && type != EventType::BluetoothChanged) ||
        (_page == Page::Bluetooth && type == EventType::BluetoothChanged)) {
        _notice = nullptr;
        drawStatus();
    }
}

void Radios::networks(bool rescan) {
    auto& net=os.wifi;
    _page=Page::Networks;
    if (rescan) { _first=0; net.scan(); }
    header(Ark::tr("Choose Wi-Fi","Выбор Wi-Fi"));
    if (!net.count()) label(net.state()==WifiState::Scanning?Ark::tr("Scanning 2.4 GHz...","Поиск сетей 2,4 ГГц..."):
        net.state()==WifiState::ScanFailed?Ark::tr("Scan failed","Ошибка поиска"):Ark::tr("No visible networks","Нет доступных сетей"),160,96,Muted);
    for (int i=0;i<3 && i+_first<net.count();++i) {
        char name[33]; strcpy(name,net.network(i+_first));
        for (char* c=name;*c;++c) if (uint8_t(*c)<32) *c='?';
        button(10,41+i*39,300,38,name);
    }
    button(10,160,100,41,Ark::tr("Rescan","Повторить")); button(110,160,100,41,Ark::tr("Hidden","Скрытая"));
    if (net.count()>3) button(210,160,100,41,Ark::tr("More >","Ещё >"),true);
}

void Radios::drawStatus() {
    const bool wifi = _page == Page::Wifi;
    header(wifi ? "Wi-Fi" : "Bluetooth");
    const char* state = Ark::tr("Off","Выкл.");
    const char* primary = Ark::tr("Connect","Подключить");
    const char* secondary = nullptr;
    char line[64] = {};
    const auto& net = os.wifi;
    if (wifi) {
        const char* detail = Ark::tr("Choose a 2.4 GHz network","Выберите сеть 2,4 ГГц");
        switch (net.state()) {
            case WifiState::Off: case WifiState::Scanned: case WifiState::ScanFailed: case WifiState::Scanning: break;
            case WifiState::Failed: state = Ark::tr("Connection failed","Ошибка подключения"); detail = Ark::tr("Check the network name and password","Проверьте имя сети и пароль"); break;
            case WifiState::TimedOut: state = Ark::tr("Timed out","Время истекло"); break;
            case WifiState::Disconnected: state = Ark::tr("Connection lost","Связь потеряна"); break;
            case WifiState::Connecting: state = Ark::tr("Connecting...","Подключение..."); detail = Ark::tr("Waiting for an IP address","Получение IP-адреса"); primary = Ark::tr("Cancel","Отмена"); break;
            case WifiState::Connected:
                state = Ark::tr("Connected","Подключено");
                primary = Ark::tr("Disconnect","Отключить");
                secondary = Ark::tr("Ping gateway","Проверить шлюз");
                snprintf(line, sizeof line, "%s   /   %ld dBm", net.ip().toString().c_str(), (long)net.rssi());
                switch (net.pingState()) {
                    case PingState::Pending: secondary = Ark::tr("Pinging...","Проверка..."); break;
                    case PingState::Reply: snprintf(line, sizeof line, Ark::tr("Gateway replied in %lu ms","Шлюз ответил за %lu мс"), (unsigned long)net.pingMs()); break;
                    case PingState::Timeout: detail = Ark::tr("No reply from the gateway","Шлюз не отвечает"); line[0] = 0; break;
                    case PingState::Error: detail = Ark::tr("Ping failed","Ошибка проверки"); line[0] = 0; break;
                    default: break;
                }
                break;
        }
        if (!line[0]) snprintf(line, sizeof line, "%s", detail);
    } else {
        const auto& bt = os.bluetooth;
        state = bt.connected() ? Ark::tr("Client connected","Клиент подключён") : bt.enabled() ? Ark::tr("Listening","Ожидание") : Ark::tr("Off","Выкл.");
        primary = bt.enabled() ? Ark::tr("Turn off","Выключить") : Ark::tr("Turn on","Включить");
        if (bt.connected()) secondary = Ark::tr("Send hello","Приветствие");
        snprintf(line, sizeof line, Ark::tr("%s   /   Device name: ArkOS","%s   /   Имя: ArkOS"), bt.transport());
    }
    os.display.fillRoundRect(14, 46, 292, 89, 12, Card);
    label(state, 160, 76, Mint, Card, MC_DATUM, 4);
    label(_notice ? _notice : line, 160, 108, Muted, Card);
    if (secondary) button(12, 148, 148, 44, secondary);
    button(secondary ? 160 : 12, 148, secondary ? 148 : 296, 44, primary, true);
}

void Radios::highlight(uint16_t color) {
    const int width = _keyY < KeyY + 4 * KeySize ? KeySize : 64;
    const int y = KeyY + ((_keyY - KeyY) / KeySize) * KeySize;
    os.display.drawRoundRect((_keyX / width) * width + 1, y + 1, width - 2, KeySize - 2, 8, color);
}

void Radios::press(int x, int y) {
    _keyX = x;
    _keyY = y;
    _highlight = (_page == Page::Ssid || _page == Page::Password) && y >= KeyY && y < KeyY + 5 * KeySize;
    if (_highlight) highlight(Mint);
}

void Radios::unpress() {
    if (_highlight) highlight(Background);
    _highlight = false;
}

void Radios::tap(int x, int y) {
    if (_page==Page::Networks) {
        auto& net=os.wifi;
        if (y<41 || y>=201 || x<10 || x>=310) return;
        if (y>=160 && x<110) { networks(true); return; }
        if (y>=160 && x>=210) {
            _first=(_first+3<net.count())?_first+3:0; networks(); return;
        }
        _picked=y<160;
        if (_picked && (y>=158 || !net.network(_first+(y-41)/39))) return;
        if (net.state()==WifiState::Scanning) net.disconnect();
        strcpy(_ssid,_picked?net.network(_first+(y-41)/39):"");
        memset(_password,0,sizeof _password);
        _caps=_symbols=false; _page=_picked?Page::Password:Page::Ssid;
        drawKeyboard(); return;
    }
    if (_page == Page::Ssid || _page == Page::Password) {
        // Use the key shown on contact. A few pixels of drift at lift-off
        // must not select the neighbouring key. The driver cancels drags.
        key(_keyX, _keyY);
        return;
    }
    if (y < 148 || y >= 192 || x < 12 || x >= 308) return;
    _notice = nullptr;
    if (_page == Page::Bluetooth) {
        auto& bt = os.bluetooth;
        if (x < 160 && bt.connected()) {
            static const uint8_t hello[] = "Hello from ArkOS!\r\n";
            _notice = bt.write(hello, sizeof hello - 1) ? Ark::tr("Message queued","Сообщение в очереди") : Ark::tr("Could not send message","Ошибка отправки");
        } else if (bt.enabled()) bt.stop();
        else if (!bt.start()) _notice = Ark::tr("Bluetooth could not start","Ошибка запуска Bluetooth");
    } else if (os.wifi.connected() && x < 160) {
        if (os.wifi.pingState() == PingState::Pending) return;
        if (!os.wifi.ping(os.wifi.gateway())) _notice = Ark::tr("Gateway unavailable","Шлюз недоступен");
    } else if (os.wifi.connected() || os.wifi.state() == WifiState::Connecting) {
        os.wifi.disconnect();
    } else {
        networks(true);
        return;
    }
    drawStatus();
}

const char* Radios::keys() const {
    return layout(_caps, _symbols);
}

void Radios::drawField(bool heading) {
    const bool secret = _page == Page::Password;
    if (os.display.fontLoaded) os.display.unloadFont();
    if (heading) {
        os.display.fillRect(0, 0, 66, 40, Background);
        label(secret ? Ark::tr("< Key","< Ключ") : "SSID", 12, 20, Mint, Background, ML_DATUM);
    }
    os.display.fillRect(66, 11, 210, 18, Background);
    const size_t length = strlen(secret ? _password : _ssid);
    char text[48];
    if (!length) snprintf(text, sizeof text, "%s", secret ? Ark::tr("Blank for open Wi-Fi","Для открытой - пусто") : Ark::tr("Network name","Имя сети"));
    else if (secret) snprintf(text, sizeof text, "%.*s  (%u)", (int)min(length, size_t(16)), "****************", (unsigned)length);
    else {
        const char* visible = _ssid;
        while (*visible && os.display.textWidth(visible, 2) > 203) ++visible;
        snprintf(text, sizeof text, "%s", visible);
    }
    label(text, 66, 20, length ? White : Muted, Background, ML_DATUM);
    for (char* p = strchr(text,'`'); p; p = strchr(p+1,'`')) {
        *p = 0;
        grave(66+os.display.textWidth(text,2),20,Background);
        *p = '`';
    }
}

void Radios::drawKeyboard(const char* previous) {
    if (!previous) header("");
    drawField(true);
    const char* layout = keys();
    for (int i = 0; i < 40; ++i) {
        if (previous && previous[i] == layout[i]) continue;
        const char label[] = {layout[i], 0};
        const int x = (i % 10) * KeySize, y = KeyY + (i / 10) * KeySize;
        button(x,y,KeySize,KeySize,label);
        if (layout[i]=='`') grave(x+14,y+16,Highlight);
    }
    const char* actions[] = {_caps && !_symbols ? "abc" : "ABC", _symbols ? "abc" : "!@#", Ark::tr("Space","Пробел"), Ark::tr("Del","Стереть"),
                            _page == Page::Ssid ? Ark::tr("Next","Далее") : Ark::tr("Join","Войти")};
    for (int i = 0; i < 5; ++i) {
        if (previous && (i == 2 || i == 3)) continue;
        button(i * 64, KeyY + 4 * KeySize, 64, KeySize, actions[i], i == 4);
    }
}

void Radios::key(int x, int y) {
    const bool secret = _page == Page::Password;
    const char* previous = keys();
    if (y < KeyY) {
        if (secret && x < 64) {
            if (_picked) { close(); networks(); return; }
            _page = Page::Ssid;
            _caps = _symbols = false;
            drawKeyboard(previous);
        }
        return;
    }
    const int row = (y - KeyY) / KeySize;
    char* value = secret ? _password : _ssid;
    const size_t length = strlen(value);
    const size_t capacity = secret ? sizeof _password : sizeof _ssid;
    if (row < 4 || (row == 4 && x / 64 == 2)) {
        if (length + 1 < capacity) {
            value[length] = row == 4 ? ' ' : keys()[row * 10 + x / KeySize];
            value[length + 1] = 0;
            drawField();
        }
    } else if (row == 4) {
        switch (x / 64) {
            case 0: _caps = _symbols || !_caps; _symbols = false; drawKeyboard(previous); break;
            case 1: _caps = false; _symbols = !_symbols; drawKeyboard(previous); break;
            case 3: if (length) { value[length - 1] = 0; drawField(); } break;
            case 4:
                if (!secret) {
                    if (!length) return;
                    _page = Page::Password;
                    _caps = _symbols = false;
                    drawKeyboard(previous);
                } else {
                    if (!os.wifi.connect(_ssid, _password)) _notice = Ark::tr("Could not start connection","Не удалось подключиться");
                    memset(_password, 0, sizeof _password);
                    _page = Page::Wifi;
                    drawStatus();
                }
                break;
        }
    }
}
#endif

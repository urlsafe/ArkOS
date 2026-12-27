#include "Radios.h"
#include "gfx.h"

using namespace Ark;
namespace Fonts = AuroraFonts;

namespace {
constexpr int KeyY = 40, KeySize = 32;
constexpr uint16_t Background = Color::WinBodyBot;

void button(int x, int y, int w, int h, const char* text, bool accent = false) {
    const uint16_t bg = accent ? Color::Indigo : Color::WinTitle;
    fillRoundRect(x + 2, y + 2, w - 4, h - 4, 7, bg);
    drawText(Fonts::button, text, x + w / 2, y + h / 2, Color::White, bg, MC_DATUM);
}

void header(const char* title) {
    tft.fillRect(0, 0, 320, 204, Background);
    drawText(Fonts::title, title, 16, 20, Color::White, Background, ML_DATUM);
    button(278, 3, 36, 34, "×");
}
}  // namespace

void Radios::open(bool wifi) {
    _page = wifi ? Page::Wifi : Page::Bluetooth;
    _notice = nullptr;
    drawStatus();
}

void Radios::close() {
    memset(_password, 0, sizeof _password);
    memset(_ssid, 0, sizeof _ssid);
}

void Radios::refresh(EventType type) {
    if ((_page == Page::Wifi && type != EventType::BluetoothChanged) ||
        (_page == Page::Bluetooth && type == EventType::BluetoothChanged)) {
        _notice = nullptr;
        drawStatus();
    }
}

void Radios::drawStatus() {
    const bool wifi = _page == Page::Wifi;
    header(wifi ? "Wi-Fi" : "Bluetooth");
    const char* state = "Off";
    const char* primary = "Connect";
    const char* secondary = nullptr;
    char line[64] = {};
    const auto& net = os.wifi;
    if (wifi) {
        const char* detail = "Enter the name of a 2.4 GHz network";
        switch (net.state()) {
            case WifiState::Off: break;
            case WifiState::Failed: state = "Connection failed"; detail = "Check the network name and password"; break;
            case WifiState::TimedOut: state = "Timed out"; break;
            case WifiState::Disconnected: state = "Connection lost"; break;
            case WifiState::Connecting: state = "Connecting..."; detail = "Waiting for an IP address"; primary = "Cancel"; break;
            case WifiState::Connected:
                state = "Connected";
                primary = "Disconnect";
                secondary = "Ping gateway";
                snprintf(line, sizeof line, "%s   ·   %ld dBm", net.ip().toString().c_str(), (long)net.rssi());
                switch (net.pingState()) {
                    case PingState::Pending: secondary = "Pinging..."; break;
                    case PingState::Reply: snprintf(line, sizeof line, "Gateway replied in %lu ms", (unsigned long)net.pingMs()); break;
                    case PingState::Timeout: detail = "No reply from the gateway"; line[0] = 0; break;
                    case PingState::Error: detail = "Ping failed"; line[0] = 0; break;
                    default: break;
                }
                break;
        }
        if (!line[0]) snprintf(line, sizeof line, "%s", detail);
    } else {
        const auto& bt = os.bluetooth;
        state = bt.connected() ? "Client connected" : bt.enabled() ? "Listening" : "Off";
        primary = bt.enabled() ? "Turn off" : "Turn on";
        if (bt.connected()) secondary = "Send hello";
        snprintf(line, sizeof line, "Classic SPP   ·   Device name: ArkOS");
    }
    fillRoundRect(14, 46, 292, 89, 12, Color::WinCard);
    drawRoundRect(14, 46, 292, 89, 12, Color::WinCardEdge);
    drawText(Fonts::title, state, 160, 76, Color::CyanLight, Color::WinCard, MC_DATUM);
    drawText(Fonts::body, _notice ? _notice : line, 160, 108, Color::TextMid, Color::WinCard, MC_DATUM);
    if (secondary) button(12, 148, 148, 44, secondary);
    button(secondary ? 160 : 12, 148, secondary ? 148 : 296, 44, primary, true);
}

void Radios::tap(int x, int y) {
    if (_page == Page::Ssid || _page == Page::Password) {
        key(x, y);
        return;
    }
    if (y < 148 || y >= 192 || x < 12 || x >= 308) return;
    _notice = nullptr;
    if (_page == Page::Bluetooth) {
        auto& bt = os.bluetooth;
        if (x < 160 && bt.connected()) {
            static const uint8_t hello[] = "Hello from ArkOS!\r\n";
            _notice = bt.write(hello, sizeof hello - 1) ? "Message queued" : "Could not send message";
        } else if (bt.enabled()) bt.stop();
        else if (!bt.start()) _notice = "Bluetooth could not start";
    } else if (os.wifi.connected() && x < 160) {
        if (os.wifi.pingState() == PingState::Pending) return;
        if (!os.wifi.ping(os.wifi.gateway())) _notice = "Gateway unavailable";
    } else if (os.wifi.connected() || os.wifi.state() == WifiState::Connecting) {
        os.wifi.disconnect();
    } else {
        _page = Page::Ssid;
        _caps = _symbols = false;
        drawKeyboard();
        return;
    }
    drawStatus();
}

const char* Radios::keys() const {
    if (_symbols) return "0123456789" "!@#$%^&*()" "-_=+[]{}\\|" ";:'\",.<>/?";
    if (_caps) return "1234567890" "QWERTYUIOP" "ASDFGHJKL~" "ZXCVBNM.-_";
    return "1234567890" "qwertyuiop" "asdfghjkl`" "zxcvbnm.-_";
}

void Radios::drawField() {
    const bool secret = _page == Page::Password;
    tft.fillRect(0, 0, 276, 40, Background);
    drawText(Fonts::button, secret ? "< Key" : "SSID", 12, 20, Color::CyanLight, Background, ML_DATUM);
    const size_t length = strlen(secret ? _password : _ssid);
    char text[40];
    if (!length) snprintf(text, sizeof text, "%s", secret ? "Blank for open Wi-Fi" : "Network name");
    else if (secret) snprintf(text, sizeof text, "%.*s  (%u)", (int)min(length, size_t(16)), "****************", (unsigned)length);
    else snprintf(text, sizeof text, "%s", _ssid + (length > 18 ? length - 18 : 0));
    drawText(Fonts::body, text, 66, 20, length ? Color::White : Color::TextMuted, Background, ML_DATUM);
}

void Radios::drawKeyboard() {
    header("");
    drawField();
    const char* layout = keys();
    for (int i = 0; i < 40; ++i) {
        const char label[] = {layout[i], 0};
        button((i % 10) * KeySize, KeyY + (i / 10) * KeySize, KeySize, KeySize, label);
    }
    const char* actions[] = {_caps ? "abc" : "ABC", _symbols ? "Letters" : "!@#", "Space", "Del",
                            _page == Page::Ssid ? "Next" : "Join"};
    for (int i = 0; i < 5; ++i) button(i * 64, KeyY + 4 * KeySize, 64, KeySize, actions[i], i == 4);
}

void Radios::key(int x, int y) {
    const bool secret = _page == Page::Password;
    if (y < KeyY) {
        if (secret && x < 64) {
            memset(_password, 0, sizeof _password);
            _page = Page::Ssid;
            drawKeyboard();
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
            case 0: _caps = !_caps; _symbols = false; drawKeyboard(); break;
            case 1: _symbols = !_symbols; drawKeyboard(); break;
            case 3: if (length) value[length - 1] = 0; drawField(); break;
            case 4:
                if (!secret) {
                    if (!length) return;
                    _page = Page::Password;
                    _caps = _symbols = false;
                    drawKeyboard();
                } else {
                    if (!os.wifi.connect(_ssid, _password)) _notice = "Could not start connection";
                    memset(_password, 0, sizeof _password);
                    _page = Page::Wifi;
                    drawStatus();
                }
                break;
        }
    }
}

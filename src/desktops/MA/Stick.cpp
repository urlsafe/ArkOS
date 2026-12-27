#ifdef ARKOS_STICK
#include <ArkOS.h>
#include <ArkKeyboard.h>
#ifdef ARKOS_INSTALLER
#include "../Installer/Package.h"
#endif

using namespace Ark;
namespace {
constexpr uint16_t base = 0x0884, card = 0x19ca, mint = 0x47d9, ink = 0xffff, gray = 0x9d58;
enum class Page { Home, Apps, Settings, Wifi, Bluetooth, Speaker, Mic, Weather, About, SSID, Password };
const char* const names[] = {"MA", "Apps", "Settings", "Wi-Fi", "Bluetooth", "Speaker", "Microphone",
                             "Weather", "About", "SSID", "Key"};
constexpr Page settings[] = {Page::Wifi, Page::Bluetooth, Page::Speaker, Page::Mic, Page::About};
constexpr Page apps[][2] = {{Page::Wifi,Page::Bluetooth}, {Page::Speaker,Page::Mic}, {Page::Weather,Page::Settings}};
const char* const groups[] = {"Network", "Audio", "System"};

void text(int x, int y, const char* s, int scale=1, uint16_t fg=ink) {
    auto& lcd = os.display;
    lcd.setTextColor(fg);
    lcd.setTextSize(scale);
    lcd.drawString(s, x, y);
}

class StickMA final : public Desktop {
    Page page = Page::Home;
    int focus = 0, group = 0, row = 0, column = -1;
    bool caps = false, symbols = false;
    char ssid[33]{}, key[65]{};
    const char* notice = nullptr;
    uint32_t last = 0;
    bool editing() const { return page == Page::SSID || page == Page::Password; }
    int count() const {
        switch (page) {
            case Page::Home: return 3;
            case Page::Apps: return 3;
            case Page::Settings: return 5;
            case Page::Wifi: return os.wifi.connected() ? 2 : 1;
            case Page::Bluetooth: return os.bluetooth.connected() ? 2 : 1;
            case Page::Speaker: return 3;
            default: return 1;
        }
    }
    void go(Page next) {
        if (page == Page::Mic) os.audio.monitor(false);
        if (next != Page::SSID && next != Page::Password) {
            memset(key, 0, sizeof key);
            memset(ssid, 0, sizeof ssid);
        }
        page = next;
#ifdef ARKOS_INSTALLER
        if (page==Page::Home) return; // Lua owns the Home screen.
#endif
        row = focus = 0;
        column = -1;
        symbols = caps = false;
        notice = nullptr;
        draw();
    }
    void button(int i, const char* label, int y=88) {
        int w = 234 / count();
        int x = 4 + i*w;
        os.display.fillRoundRect(x, y, w-3, 24, 4, focus == i ? mint : card);
        text(x + (w - 3 - int(strlen(label))*6)/2, y+8, label, 1, focus == i ? base : ink);
    }
    void keyboard(int oldRow = -1, int oldColumn = -1, bool updateField = true) {
        bool secret = page == Page::Password;
        if (updateField) {
            const char* value = secret ? key : ssid;
            size_t n = strlen(value);
            char field[34]{};
            if (secret) snprintf(field, sizeof field, "%.*s (%u)", int(min(n, size_t(20))), "********************", unsigned(n));
            else snprintf(field, sizeof field, "%s", value + (n > 29 ? n - 29 : 0));
            os.display.fillRect(40,6,200,8,base);
            text(40, 6, field);
        }
        const char* keys = Apps::layout(caps, symbols);
        const char* actions[] = {caps ? "abc" : "ABC", symbols ? "abc" : "!@#", "Space", "Del", secret ? "Join" : "Next"};
        for (int r = 0; r < 5; ++r) {
            int w = r == 4 ? 48 : 24;
            for (int c = 0; c < 240/w; ++c) {
                bool selected = row == r && (column == -1 || column == c);
                bool wasSelected = oldRow == r && (oldColumn == -1 || oldColumn == c);
                if (oldRow >= 0 && wasSelected == selected) continue;
                int x = c*w, y = 19+r*19;
                os.display.fillRect(x+1,y,w-2,17, selected ? mint : card);
                char ch[] = {r < 4 ? keys[r*10+c] : ' ', 0};
                const char* s = r < 4 ? ch : actions[c];
                text(x+(w-int(strlen(s))*6)/2,y+5,s,1,selected ? base : ink);
            }
        }
    }
    void edit() {
        if (column < 0) { column = 0; keyboard(row,-1,false); return; }
        const int previous = column;
        bool secret = page == Page::Password;
        char* value = secret ? key : ssid;
        size_t len = strlen(value);
        if (row < 4 || column == 2) {
            if (len < (secret ? 64 : 32)) {
                value[len] = row < 4 ? Apps::layout(caps,symbols)[row*10+column] : ' ';
                value[len+1] = 0;
            }
        } else if (column == 0) { caps = !caps; symbols = false; }
        else if (column == 1) { symbols = !symbols; caps = false; }
        else if (column == 3) { if (len) value[len-1] = 0; }
        else if (secret) {
            bool accepted = os.wifi.connect(ssid,key);
            go(Page::Wifi);
            if (!accepted) { notice = "Cannot connect"; text(10,74,notice,1,mint); }
            return;
        } else if (len) { go(Page::Password); return; }
        column = -1;
        if (row == 4 && previous < 2) keyboard(-1,-1,false);
        else keyboard(row,previous);
    }
    void drawFocus(int i) {
        const char* const home[] = {"Apps","Settings","Weather"};
        const char* const speaker[] = {"Test","-","+"};
        switch (page) {
            case Page::Home: button(i,home[i]); break;
            case Page::Apps: button(i,i ? names[int(apps[group][i-1])] : "Category >"); break;
            case Page::Settings:
                os.display.fillRoundRect(6,19+i*19,228,17,3,focus==i ? mint : card);
                text(13,24+i*19,names[int(settings[i])],1,focus==i ? base : ink); break;
            case Page::Speaker: button(i,speaker[i]); break;
            case Page::Wifi:
                button(i,i ? (os.wifi.pingState()==PingState::Pending ? "Pinging..." : "Ping gateway") :
                    os.wifi.state()==WifiState::Connecting ? "Cancel" : os.wifi.connected() ? "Disconnect" : "Connect"); break;
            case Page::Bluetooth: button(i,i ? "Send hello" : os.bluetooth.enabled()?"Turn off":"Turn on"); break;
            default: break;
        }
    }
    void meter() {
        int w = os.audio.level()*220/100;
        os.display.fillRect(10,58,w,10,mint);
        os.display.fillRect(10+w,58,220-w,10,card);
    }
    void draw() {
        auto& lcd = os.display;
        lcd.fillScreen(base);
        text(5,6,names[int(page)],1,mint);
        text(5,122,editing() ? "B: move  A: choose  Hold A: back" : "B: next   A: open   Hold A: home",1,gray);
        if (editing()) { keyboard(); return; }
        char line[48];
        os.clock.timeStr(line,sizeof line);
        text(202,6,line,1,gray);
        focus %= count();
        switch (page) {
            case Page::Home:
                text(10,24,line,3);
                os.clock.dateStr(line,sizeof line);
                text(126,33,line,1,gray);
                os.weather.summary(line,sizeof line);
                text(10,63,line,1,mint);
                break;
            case Page::Apps:
                text(10,35,groups[group],2);
                break;
            case Page::Wifi: {
                const char* states[] = {"Off","Connecting","Connected","Disconnected","Failed","Timed out"};
                text(10,28,states[int(os.wifi.state())],2);
                if (os.wifi.connected()) {
                    snprintf(line,sizeof line,"%s   %ld dBm",os.wifi.ip().toString().c_str(),long(os.wifi.rssi()));
                    if (os.wifi.pingState()==PingState::Reply) snprintf(line,sizeof line,"Gateway: %lu ms",(unsigned long)os.wifi.pingMs());
                    if (os.wifi.pingState()==PingState::Timeout) strcpy(line,"Ping timed out");
                    if (os.wifi.pingState()==PingState::Error) strcpy(line,"Ping failed");
                    text(10,54,line);
                }
                break;
            }
            case Page::Bluetooth:
                text(10,28,os.bluetooth.transport(),2);
                text(10,54,os.bluetooth.connected()?"Connected":os.bluetooth.enabled()?"Listening: ArkOS":"Off");
                break;
            case Page::Speaker:
                text(10,23,os.audio.outputName());
                snprintf(line,sizeof line,"Volume %u%%",os.audio.volume()); text(10,44,line,2);
                break;
            case Page::Mic:
                text(10,29,os.audio.inputName()); meter(); button(0,os.audio.listening()?"Stop":"Start meter"); break;
            case Page::Weather:
                os.weather.summary(line,sizeof line); text(10,26,line);
                text(10,46,os.weather.valid()?os.weather.status():"Open-Meteo / GeoJS",1,gray);
                text(10,62,os.clock.synced()?"NTP synced":"Clock: build time",1,gray);
                button(0,os.wifi.connected()?"Refresh":"Wi-Fi"); break;
            case Page::About:
                text(10,26,"ArkOS " ARKOS_VERSION,2); text(10,58,"This is test!"); button(0,"Home"); break;
            default: break;
        }
        for (int i=0; i<count(); ++i) drawFocus(i);
        if (notice) text(10,74,notice,1,mint);
    }
    void select() {
        notice = nullptr;
        switch (page) {
            case Page::Home: go(focus==0?Page::Apps:focus==1?Page::Settings:Page::Weather); return;
            case Page::Settings: go(settings[focus]); return;
            case Page::Apps:
                if (focus) { go(apps[group][focus-1]); return; }
                group = (group+1)%3; break;
            case Page::Wifi:
                if (focus) { if (!os.wifi.ping(os.wifi.gateway())) notice = "Gateway unavailable"; }
                else if (os.wifi.connected() || os.wifi.state()==WifiState::Connecting) os.wifi.disconnect();
                else { go(Page::SSID); return; }
                break;
            case Page::Bluetooth:
                if (focus) notice = os.bluetooth.write((const uint8_t*)"Hello!\r\n",8)?"Queued":"Send failed";
                else if (os.bluetooth.enabled()) os.bluetooth.stop();
                else if (!os.bluetooth.start()) notice="Start failed";
                break;
            case Page::Speaker:
                if (focus) os.audio.setVolume(int(os.audio.volume())+(focus==1?-10:10));
                else if (!os.audio.beep()) notice="Muted or unavailable";
                break;
            case Page::Mic: if (!os.audio.monitor(!os.audio.listening())) notice="Mic unavailable"; break;
            case Page::Weather:
                if (!os.wifi.connected()) { go(Page::Wifi); return; }
                os.weather.refresh(); break;
            case Page::About: go(Page::Home); return;
            default: edit(); return;
        }
        draw();
    }
public:
#ifdef ARKOS_INSTALLER
    void open(int app) { go(Page(int(Page::Apps)+app)); }
    bool home() const { return page==Page::Home; }
    bool atWifi() const { return page==Page::Wifi; }
#endif
    const char* name() const override { return "MA"; }
    void begin() override { go(Page::Home); Serial.println("[ui] home"); }
    void tick(uint32_t now) override {
        if (page == Page::Mic && os.audio.listening() && now-last >= 100) { meter(); last = now; }
    }
    void onEvent(const Event& e) override {
        if (e.type == EventType::Home) {
            if (editing() && column >= 0) { int old = column; column = -1; keyboard(row,old,false); }
            else if (page == Page::Password) go(Page::SSID);
#ifdef ARKOS_INSTALLER
            else if (page == Page::SSID) go(Page::Wifi);
#endif
            else go(Page::Home);
        } else if (e.type == EventType::Select) select();
        else if (e.type == EventType::Next || e.type == EventType::Previous) {
            int delta = e.type == EventType::Next ? 1 : -1;
            int& index = !editing() ? focus : column < 0 ? row : column;
            int n = !editing() ? count() : column < 0 || row == 4 ? 5 : 10;
            if (n == 1) return;
            const int oldRow = row, oldColumn = column, oldFocus = focus;
            index = (index + n + delta) % n;
            if (editing()) keyboard(oldRow,oldColumn,false);
            else { drawFocus(oldFocus); drawFocus(focus); }
        } else if (!editing()) {
            if ((e.type == EventType::Minute || e.type == EventType::WeatherChanged) &&
                page != Page::Home && page != Page::Weather) {
                char time[8]; os.clock.timeStr(time,sizeof time);
                os.display.fillRect(202,6,38,8,base); text(202,6,time,1,gray);
            } else if (e.type == EventType::Minute || e.type == EventType::WeatherChanged ||
                       (page == Page::Wifi && (e.type == EventType::WifiChanged || e.type == EventType::PingFinished)) ||
                       (page == Page::Bluetooth && e.type == EventType::BluetoothChanged)) draw();
        }
    }
};
} // namespace

#ifdef ARKOS_INSTALLER
namespace Desk {
static StickMA views;
Desktop& systemApps() { return views; }
void openApp(int id) { views.open(id); }
bool atHome() { return views.home(); }
bool atWifi() { return views.atWifi(); }
}
#else
Desktop& Ark::desktop() { static StickMA desk; return desk; }
#endif
#endif

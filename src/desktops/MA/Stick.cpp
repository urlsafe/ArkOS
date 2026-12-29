#ifdef ARKOS_STICK
#include <ArkOS.h>
#include <ArkKeyboard.h>
#include <Launcher.h>
#include <RunRun.h>
#include <SystemUI.h>

using namespace Ark;
namespace {
uint16_t base=0x0884;
constexpr uint16_t card = 0x19ca, mint = 0x47d9, ink = 0xffff, gray = 0x9d58;
enum class Page { Home, Apps, Settings, Wifi, Bluetooth, Speaker, Mic, Weather, About, SSID, Password, Appearance, Installer, Networks };
const char* const names[] = {"MA", "Apps", "Settings", "Wi-Fi", "Bluetooth", "Speaker", "Microphone",
                             "Time & weather", "About", "SSID", "Key", "Appearance", "Desktops", "Choose Wi-Fi"};
constexpr Page settings[] = {Page::Wifi, Page::Bluetooth, Page::Speaker, Page::Mic, Page::Weather, Page::Appearance,
#ifdef ARKOS_INSTALLER
    Page::Installer,
#endif
    Page::About};
const char* title(Page page) {
    static const char* const ru[]={"MA","Приложения","Настройки","Wi-Fi","Bluetooth","Динамик","Микрофон",
        "Время и погода","О системе","SSID","Ключ","Оформление","Оболочки","Выбор Wi-Fi"};
    return (russian()?ru:names)[int(page)];
}

void text(int x, int y, const char* s, int scale=1, uint16_t fg=ink) {
    if (Text::extended(s)) { Text::draw(s,x,y,fg,scale); return; }
    auto& lcd = os.display;
    lcd.setTextColor(fg);
    lcd.setTextSize(scale);
    lcd.drawString(s, x, y);
}

class StickMA final : public Desktop {
    Page page = Page::Home;
    int focus = 0, row = 0, column = -1;
    Apps::Notifications shade;
    bool caps = false, symbols = false, picked = false;
    char ssid[33]{}, key[65]{};
    const char* notice = nullptr;
    uint32_t last = 0;
    bool editing() const { return page == Page::SSID || page == Page::Password; }
    int count() const {
        switch (page) {
            case Page::Home: return 4+Desk::launcher.count();
            case Page::Appearance: return 4;
            case Page::Settings: return sizeof settings/sizeof *settings;
            case Page::About: return 2;
            case Page::Wifi: return os.wifi.connected() ? 2 : 1;
            case Page::Networks: return os.wifi.count()+2;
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
        int w = 234 / (page==Page::Home?3:count());
        int x = 4 + i*w;
        os.display.fillRoundRect(x, y, w-3, 24, 4, focus == i ? mint : card);
        text(x + (w - 3 - Text::columns(label)*6)/2, y+8, label, 1, focus == i ? base : ink);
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
        const char* actions[] = {caps ? "abc" : "ABC", symbols ? "abc" : "!@#", Ark::tr("Space","Пробел"), Ark::tr("Del","Стереть"), secret ? Ark::tr("Join","Войти") : Ark::tr("Next","Далее")};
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
                text(x+(w-Text::columns(s)*6)/2,y+5,s,1,selected ? base : ink);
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
            if (!accepted) { notice = Ark::tr("Cannot connect","Нет подключения"); text(10,74,notice,1,mint); }
            return;
        } else if (len) { go(Page::Password); return; }
        column = -1;
        if (row == 4 && previous < 2) keyboard(-1,-1,false);
        else keyboard(row,previous);
    }
    void drawFocus(int i) {
        const char* const home[] = {Ark::tr("Apps","Приложения"),Ark::tr("Settings","Настройки"),Ark::tr("Alerts","Уведомления")};
        const char* const speaker[] = {Ark::tr("Test","Тест"),"-","+"};
        switch (page) {
            case Page::Home:
                if (i<3) button(i,home[i]);
                else if (i==3 || i==focus || (i==4 && focus<4)) {
                    int x=i==3?4:120;
                    os.display.fillRoundRect(x,61,114,22,4,i==focus?mint:card);
                    text(x+6,68,i==3?"ArkStore":Desk::launcher.caption(i-4),1,i==focus?base:ink);
                }
                break;
            case Page::Settings: {
                int x=5+116*(i%2), y=21+i/2*23;
                os.display.fillRoundRect(x,y,113,20,3,focus==i ? mint : card);
                text(x+6,y+6,title(settings[i]),1,focus==i ? base : ink); break;
            }
            case Page::Appearance: {
                auto& look=Apps::appearance();
                char label[34];
                if (!i) snprintf(label,sizeof label,Ark::tr("Theme: %s","Тема: %s"),look.themeName());
                else if (i==1) snprintf(label,sizeof label,Ark::tr("Brightness: %u%%","Яркость: %u%%"),look.brightnessPercent());
                else if (i==2) strcpy(label,look.widgets?Ark::tr("Home widgets: On","Виджеты: вкл."):Ark::tr("Home widgets: Off","Виджеты: выкл."));
                else strcpy(label,russian()?"Язык: RUS":"Language: ENG");
                os.display.fillRoundRect(6,20+i*21,228,19,3,focus==i?mint:card);
                text(13,25+i*21,label,1,focus==i?base:ink); break;
            }
            case Page::About: button(i,i?Ark::tr("Tools","Сервис"):Ark::tr("Home","Главная")); break;
            case Page::Speaker: button(i,speaker[i]); break;
            case Page::Wifi:
                button(i,i ? (os.wifi.pingState()==PingState::Pending ? Ark::tr("Pinging...","Проверка...") : Ark::tr("Ping gateway","Проверить шлюз")) :
                    os.wifi.state()==WifiState::Connecting ? Ark::tr("Cancel","Отмена") : os.wifi.connected() ? Ark::tr("Disconnect","Отключить") : Ark::tr("Connect","Подключить")); break;
            case Page::Bluetooth: button(i,i ? Ark::tr("Send hello","Приветствие") : os.bluetooth.enabled()?Ark::tr("Turn off","Выключить"):Ark::tr("Turn on","Включить")); break;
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
        const uint16_t palette[]={0x0884,0x08cb,0x2804};
        base=palette[Apps::appearance().theme];
        lcd.fillScreen(base);
        text(5,6,title(page),1,mint);
        text(5,122,editing() ? Ark::tr("B: move  A: choose  Hold A: back","B: далее  A: выбор  Долго A: назад") : Ark::tr("B: next   A: open   Hold A: back","B: далее  A: открыть  Долго A: назад"),1,gray);
        if (editing()) { keyboard(); return; }
        char line[48];
        os.clock.timeStr(line,sizeof line);
        text(202,6,line,1,gray);
        focus %= count();
        switch (page) {
            case Page::Networks: {
                int n=os.wifi.count();
                if (!n) text(7,25,os.wifi.state()==WifiState::Scanning?Ark::tr("Scanning 2.4 GHz...","Поиск сетей 2,4 ГГц..."):
                    os.wifi.state()==WifiState::ScanFailed?Ark::tr("Scan failed","Ошибка поиска"):Ark::tr("No visible networks","Нет доступных сетей"),1,gray);
                for (int i=focus/5*5;i<count() && i<focus/5*5+5;++i) {
                    int y=(n?20:42)+(i%5)*19;
                    lcd.fillRoundRect(4,y,232,17,3,i==focus?mint:card);
                    text(10,y+5,i==n?Ark::tr("Rescan","Повторить"):i>n?Ark::tr("Hidden network","Скрытая сеть"):os.wifi.network(i),1,i==focus?base:ink);
                }
                return;
            }
            case Page::Home:
                if (!Apps::appearance().widgets) break;
                text(10,22,line,2);
                os.clock.dateStr(line,sizeof line);
                text(126,26,line,1,gray);
                os.weather.summary(line,sizeof line);
                text(10,45,line,1,mint);
                break;
            case Page::Wifi: {
                const char* states[] = {Ark::tr("Off","Выкл."),Ark::tr("Connecting","Подключение"),Ark::tr("Connected","Подключено"),Ark::tr("Disconnected","Отключено"),Ark::tr("Failed","Ошибка"),Ark::tr("Timed out","Время истекло"),Ark::tr("Scanning","Поиск"),Ark::tr("Offline","Без сети"),Ark::tr("Scan failed","Ошибка поиска")};
                text(10,28,states[int(os.wifi.state())],2);
                if (os.wifi.connected()) {
                    snprintf(line,sizeof line,"%s   %ld dBm",os.wifi.ip().toString().c_str(),long(os.wifi.rssi()));
                    if (os.wifi.pingState()==PingState::Reply) snprintf(line,sizeof line,Ark::tr("Gateway: %lu ms","Шлюз: %lu мс"),(unsigned long)os.wifi.pingMs());
                    if (os.wifi.pingState()==PingState::Timeout) strcpy(line,Ark::tr("Ping timed out","Шлюз не отвечает"));
                    if (os.wifi.pingState()==PingState::Error) strcpy(line,Ark::tr("Ping failed","Ошибка проверки"));
                    text(10,54,line);
                }
                break;
            }
            case Page::Bluetooth:
                text(10,28,os.bluetooth.transport(),2);
                text(10,54,os.bluetooth.connected()?Ark::tr("Connected","Подключено"):os.bluetooth.enabled()?Ark::tr("Listening: ArkOS","Ожидание: ArkOS"):Ark::tr("Off","Выкл."));
                break;
            case Page::Speaker:
                text(10,23,os.audio.outputName());
                snprintf(line,sizeof line,Ark::tr("Volume %u%%","Громкость %u%%"),os.audio.volume()); text(10,44,line,2);
                break;
            case Page::Mic:
                text(10,29,os.audio.inputName()); meter(); button(0,os.audio.listening()?Ark::tr("Stop","Стоп"):Ark::tr("Start meter","Измерить уровень")); break;
            case Page::Weather:
                os.weather.summary(line,sizeof line); text(10,26,line);
                text(10,46,os.weather.valid()?os.weather.status():"Open-Meteo / GeoJS",1,gray);
                text(10,62,os.clock.synced()?Ark::tr("NTP synced","Время по NTP"):Ark::tr("Clock: build time","Время сборки"),1,gray);
                button(0,os.wifi.connected()?Ark::tr("Refresh","Обновить"):"Wi-Fi"); break;
            case Page::About:
                text(10,26,"ArkOS " ARKOS_VERSION,2); text(10,58,Ark::tr("This is test!","Тестовая версия")); drawFocus(0); drawFocus(1); break;
            default: break;
        }
        for (int i=0; i<count(); ++i) drawFocus(i);
        if (notice) text(10,page==Page::Appearance?103:74,notice,1,mint);
    }
    void select() {
        notice = nullptr;
        switch (page) {
            case Page::Home:
                if (!focus) Desk::launcher.menu();
                else if (focus==1) go(Page::Settings);
                else if (focus==2) shade.open();
                else if (focus==3) Desk::launcher.shop();
                else Desk::launcher.launch(focus-4);
                return;
            case Page::Settings:
                if (settings[focus]>=Page::Wifi && settings[focus]<=Page::Weather &&
                    Desk::redirect(Feature(int(settings[focus])-int(Page::Wifi)))) return;
#ifdef ARKOS_INSTALLER
                if (settings[focus]==Page::Installer) { Desk::openInstaller(); return; }
#endif
                go(settings[focus]); return;
            case Page::Appearance: {
                auto& look=Apps::appearance();
                if (!focus) look.theme=(look.theme+1)%3;
                else if (focus==1) { look.light=(look.light+1)%5; look.applyLight(); }
                else if (focus==2) look.widgets=!look.widgets;
                else { if (!setRussian(!russian())) notice=Ark::tr("Could not save","Ошибка сохранения"); break; }
                if (!look.save()) notice=Ark::tr("Could not save","Ошибка сохранения");
                break;
            }
            case Page::Wifi:
                if (focus) { if (!os.wifi.ping(os.wifi.gateway())) notice = Ark::tr("Gateway unavailable","Шлюз недоступен"); }
                else if (os.wifi.connected() || os.wifi.state()==WifiState::Connecting) os.wifi.disconnect();
                else { os.wifi.scan(); go(Page::Networks); return; }
                break;
            case Page::Networks:
                if (focus==os.wifi.count()) { os.wifi.scan(); go(Page::Networks); return; }
                picked=focus<os.wifi.count();
                if (picked) strcpy(ssid,os.wifi.network(focus));
                else if (os.wifi.state()==WifiState::Scanning) os.wifi.disconnect();
                go(picked?Page::Password:Page::SSID); return;
            case Page::Bluetooth:
                if (focus) notice = os.bluetooth.write((const uint8_t*)"Hello!\r\n",8)?Ark::tr("Queued","В очереди"):Ark::tr("Send failed","Ошибка отправки");
                else if (os.bluetooth.enabled()) os.bluetooth.stop();
                else if (!os.bluetooth.start()) notice=Ark::tr("Start failed","Ошибка запуска");
                break;
            case Page::Speaker:
                if (focus) os.audio.setVolume(int(os.audio.volume())+(focus==1?-10:10));
                else if (!os.audio.beep()) notice=Ark::tr("Muted or unavailable","Звук выключен или недоступен");
                break;
            case Page::Mic: if (!os.audio.monitor(!os.audio.listening())) notice=Ark::tr("Mic unavailable","Микрофон недоступен"); break;
            case Page::Weather:
                if (!os.wifi.connected()) { if (!Desk::redirect(Feature::Wifi)) go(Page::Wifi); return; }
                os.weather.refresh(); break;
            case Page::About: if (focus) Desk::launcher.tools(); else go(Page::Home); return;
            default: edit(); return;
        }
        draw();
    }
public:
#ifdef ARKOS_INSTALLER
    void open(int app) { go(Page(int(Page::Apps)+app)); }
    void restore() { draw(); }
    bool home() const { return page==Page::Home; }
    bool atWifi() const { return page==Page::Wifi; }
#endif
    const char* name() const override { return "MA"; }
    bool canPrompt() const override { return page==Page::Home && !shade.visible(); }
    void begin() override {
        Apps::appearance().load(); Desk::launcher.scan();
        go(Page::Home); Serial.println("[ui] home");
    }
    void tick(uint32_t now) override {
        if (shade.visible()) return;
        if (Desk::launcher.active()) {
            Desk::launcher.tick(now);
            if (!Desk::launcher.active()) draw();
            return;
        }
        if (page == Page::Mic && os.audio.listening() && now-last >= 100) { meter(); last = now; }
    }
    void onEvent(const Event& e) override {
        if (shade.visible()) { if (shade.event(e)) draw(); return; }
        if (Desk::launcher.active()) {
            Desk::launcher.event(e);
            if (!Desk::launcher.active()) draw();
            return;
        }
        if (e.type == EventType::Home) {
            if (editing() && column >= 0) { int old = column; column = -1; keyboard(row,old,false); }
            else if (page == Page::Password) go(picked?Page::Networks:Page::SSID);
            else if (page == Page::SSID || page==Page::Networks) go(Page::Wifi);
            else if (page!=Page::Home && page!=Page::Settings) go(Page::Settings);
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
            else if (page==Page::Networks) draw();
            else {
                drawFocus(oldFocus); drawFocus(focus);
                if (page==Page::Home && oldFocus>4 && focus<4) drawFocus(4);
            }
        } else if (!editing()) {
            if ((e.type == EventType::Minute || e.type == EventType::WeatherChanged) &&
                page != Page::Home && page != Page::Weather) {
                char time[8]; os.clock.timeStr(time,sizeof time);
                os.display.fillRect(202,6,38,8,base); text(202,6,time,1,gray);
            } else if (e.type == EventType::Minute || e.type == EventType::WeatherChanged ||
                       ((page == Page::Wifi || page==Page::Networks) && (e.type == EventType::WifiChanged || e.type == EventType::PingFinished)) ||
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
void repaintSystemApp() { views.restore(); }
bool atHome() { return views.home(); }
bool atWifi() { return views.atWifi(); }
}
#else
Desktop& Ark::desktop() { static StickMA desk; return desk; }
#endif
#endif

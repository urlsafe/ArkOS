#include <ArkOS.h>
#include <Boot.h>
#include <Storage.h>
#include <Recovery.h>
#include <Store.h>
#include <Launcher.h>
#include <ZsaSH.h>
#include <SystemUI.h>
#ifndef ARKOS_STICK
#include <Controls.h>
#include <Radios.h>
#endif

namespace Desk {
using Ark::Event;
using Ark::EventType;
using Ark::os;

namespace {
enum class Mode { Menu, Wifi, Wait, Fetch, Shop, Desktop, Alert };
constexpr uint16_t white=0xffff, dim=0x9cf3, surface=0x18e3;
#ifdef ARKOS_STICK
constexpr int top=22, step=18;
#else
constexpr int top=35, step=35;
#endif

void line(const char* text, int x, int y, uint16_t ink=white, uint16_t bg=0) {
#ifdef ARKOS_STICK
    if (Ark::Text::extended(text)) { Ark::Text::draw(text,x,y-4,ink); return; }
    os.display.setTextColor(ink);
    os.display.setTextSize(1);
    os.display.drawString(text,x,y-4);
#else
    ::Apps::label(text,x,y,ink,bg,ML_DATUM);
#endif
}

int digit(char c) {
    if (c>='0' && c<='9') return c-'0';
    return c>='a' && c<='f' ? c-'a'+10 : -1;
}

class Installer final : public Ark::Desktop {
    Mode mode=Mode::Menu;
    bool installed=false, autoStart=false, pending=false, receiving=false;
    bool checked=false;
    int focus=0, first=0, pressed=-1;
    uint32_t since=0;
    char request[25]{};
#ifndef ARKOS_STICK
    Radios wifi;
#endif

    int pageItems() const { return min(3,int(store.list.count)-first); }
    int count() const {
        if (mode!=Mode::Shop) return installed?5:4;
        return pageItems()+1+(store.list.count>3?1:0);
    }
    void draw(const char* status=nullptr) {
        const bool shop=mode==Mode::Shop;
        auto& d=os.display;
        d.fillScreen(0);
        line(shop?Ark::tr("Desktop shop","Магазин оболочек"):"ArkOS-Installer",10,top/2);
        line(os.wifi.connected()?Ark::tr("Wi-Fi on","В сети"):Ark::tr("Offline","Без сети"),ARK_SCREEN_W-73,top/2,dim);
        const char* const rows[]={"EasyWave","MinimalAurora",Ark::tr("Desktop shop...","Магазин..."),Ark::tr("Wi-Fi setup","Настройка Wi-Fi"),Ark::tr("Resume","Продолжить")};
        for (int i=0; i<count(); ++i) {
            const int y=top+i*step, mid=y+step/2;
            const bool selected=i==focus;
            const uint16_t bg=selected?white:surface, fg=selected?0:white;
            d.fillRoundRect(6,y,ARK_SCREEN_W-12,step-2,4,bg);
            const char* text=rows[i];
            const char* extra=i==0?Ark::tr("Offline","Без сети"):i==1?"Old":i==4?active.name:">";
            if (shop) {
                if (i==count()-1) { text=Ark::tr("< Back","< Назад"); extra=""; }
                else if (i==pageItems()) { text=Ark::tr("Next page","Далее"); extra=">"; }
                else {
                    const auto& item=store.list.items[first+i];
                    text=item.name;
                    extra=(!strcmp(item.id,"aurora") || !strcmp(item.id,"minimalaurora"))?"Old":item.author;
                }
            }
            line(text,14,mid,fg,bg);
            char shortText[17];
            snprintf(shortText,sizeof shortText,"%.16s",extra);
            line(shortText,ARK_SCREEN_W/2+8,mid,selected?0:dim,bg);
        }
        if (!status && Ark::Storage::temporary()) status=Ark::tr("No microSD: changes lost on reset","Нет microSD: до перезапуска");
        if (!status) {
#ifdef ARKOS_STICK
            status=Ark::tr("B: move   A: open   USB ready","B: далее  A: открыть  USB готов");
#else
            status=shop?Ark::tr("Choose a desktop to install","Выберите оболочку для установки"):Ark::tr("Select a desktop or send .adesk via USB","Выберите оболочку или .adesk по USB");
#endif
        }
        line(packageMessage(status),10,ARK_SCREEN_H-13,dim);
    }
    void menu(const char* status=nullptr) {
        stopShell();
        mode=Mode::Menu; focus=0; pressed=-1; autoStart=pending=receiving=false;
        request[0]=0;
        draw(status);
        Serial.println("[installer] menu");
    }
    void alert(bool runtime=true,bool rollback=true) {
        stopShell();
        if (rollback && ZsaSH::restore("active")) installed=store.load();
        mode=Mode::Alert; autoStart=receiving=pending=false;
        const char* reason=runtime?warning():nullptr;
        if (reason) {
            char text[320];
            snprintf(text,sizeof text,Ark::tr("Malicious code detected by firmware\n%s\nPossible unsafe behavior. Shell stopped. Press to return.","Обнаружен опасный код\n%s\nОболочка остановлена. Нажмите для возврата."),reason);
            Ark::Boot::show(Ark::Boot::Screen::Warning,text);
        } else {
            Ark::Boot::show(Ark::Boot::Screen::DeskError,Ark::tr("Read more: Desktop failed. Check code and device requirements, or reinstall a compatible shell.\nError code: D02\nPress to return to Installer.","Сбой оболочки. Проверьте код и совместимость с платой или установите заново.\nКод: D02\nНажмите для возврата."));
        }
        since=millis();
    }
    void launch(bool running=false) {
        if (!running) {
            if (!store.load()) { alert(false); return; }
            if (!startShell(store.buffer,store.size)) { alert(); return; }
        }
        mode=Mode::Desktop; autoStart=receiving=false;
        Serial.printf("[installer] starting %s\n",active.id);
    }
    void save(const char* data, size_t size, const char* hash=nullptr) {
        if (!store.install(data,size,hash)) {
            if (hash) Serial.println("ARK:ERROR");
            if (store.shellError) { alert(true,false); return; }
            menu(store.error);
            return;
        }
        if (hash) Serial.println("ARK:SAVED");
        installed=true;
        launch(true);
    }
    void connect() {
        if (!os.enabled(Ark::Feature::Wifi)) { menu(Ark::tr("Wi-Fi disabled in SYA!","Wi-Fi отключён в SYA!")); return; }
        mode=Mode::Wifi;
#ifdef ARKOS_STICK
        openApp(2);
        if (!os.wifi.connected() && os.wifi.state()!=Ark::WifiState::Connecting)
            systemApps().onEvent({EventType::Select,0,0});
#else
        os.display.fillScreen(0);
        line("< Installer",10,221);
        wifi.open(true);
        if (!os.wifi.connected() && os.wifi.state()!=Ark::WifiState::Connecting) wifi.tap(160,170);
#endif
        Serial.println("[installer] Wi-Fi");
    }
    void closeWifi() {
#ifndef ARKOS_STICK
        wifi.close();
#endif
        if (pending && os.wifi.connected()) wait();
        else menu();
    }
    void wait() {
        mode=Mode::Wait; since=millis();
        draw(Ark::tr("Preparing HTTPS... Home to cancel","Запуск HTTPS... Домой для отмены"));
    }
    void fetch(const Item* item) {
        if (!store.start(item)) { menu(Ark::tr("Not enough memory","Недостаточно памяти")); return; }
        mode=Mode::Fetch;
        draw(item?Ark::tr("Downloading desktop...","Загрузка оболочки..."):Ark::tr("Loading catalog...","Загрузка каталога..."));
    }
    void finish() {
        if (store.error) { menu(store.error); return; }
        if (store.item) { save(store.buffer,store.size); return; }
        if (request[0]) {
            const Item* item=store.list.find(request);
            if (item) fetch(item);
            else menu(Ark::tr("Desktop unavailable","Оболочка недоступна"));
            return;
        }
        mode=Mode::Shop; first=focus=0;
        draw();
    }
    void choose(int index) {
        if (mode==Mode::Shop) {
            if (index==count()-1) { menu(); return; }
            if (index==pageItems()) {
                first+=3;
                if (first>=int(store.list.count)) first=0;
                focus=0; draw(); return;
            }
            fetch(&store.list.items[first+index]);
        } else if (index==4 && installed) launch();
        else if (index==0 || index==1) {
            store.item=nullptr;
            if (!index) save(easywave,sizeof easywave-1);
            else save(recovery,sizeof recovery-1);
        } else if (index==3) connect();
        else {
            pending=true;
            request[0]=0;
            if (!os.wifi.connected()) connect();
            else wait();
        }
    }
    // USB transfers are accepted only in Installer. One acknowledgment per 64 bytes.
    void serialLine(const char* command) override {
        if (mode!=Mode::Menu) return;
        if (!strcmp(command,"ARK:BEGIN")) {
            receiving=true; autoStart=false; store.size=0; store.item=nullptr; since=millis();
            Serial.println("ARK:READY"); return;
        }
        if (!receiving) return;
        if (!strncmp(command,"ARK:DATA:",9)) {
            const size_t len=strlen(command+9);
            if (len && len<=128 && !(len%2) && store.size+len/2<=MaxFile) {
                for (size_t i=9; i<9+len; i+=2) {
                    const int a=digit(command[i]), b=digit(command[i+1]);
                    if (a<0 || b<0) { receiving=false; Serial.println("ARK:ERROR"); return; }
                    store.buffer[store.size++]=char(a*16+b);
                }
                since=millis(); Serial.println("ARK:ACK"); return;
            }
        } else if (!strncmp(command,"ARK:END:",8) && strlen(command+8)==64) {
            receiving=false;
            save(store.buffer,store.size,command+8); return;
        }
        receiving=false; Serial.println("ARK:ERROR");
    }
public:
    bool canPrompt() const override { return mode==Mode::Desktop && onDesktop(); }
    bool busy() const override { return receiving || mode==Mode::Fetch || mode==Mode::Wait; }
    bool healthy() const override { return mode!=Mode::Alert && !autoStart; }
    const char* name() const override { return "ArkOS-Installer"; }
    bool check() override {
        checked=true;
        installed=store.load() && checkSource(store.buffer,store.size);
        return installed || (!store.size && !store.selected());
    }
    void begin() override {
        Apps::appearance().load();
        launcher.scan();
        if (Ark::Boot::skipped()) installed=false;
        else if (!checked) check();
        menu(Ark::Boot::skipped()?Ark::tr("Check skipped. Auto-start off","Без проверки и автозапуска"):installed?Ark::tr("Starting... tap or press B to stay","Старт... Коснитесь экрана или B"):nullptr);
        autoStart=installed;
        since=millis();
    }
    void reopen() {
        os.audio.monitor(false);
        menu();
    }
    void tick(uint32_t now) override {
        if (mode==Mode::Alert) { if (now-since>=8000) menu(); return; }
        if (mode==Mode::Desktop) { if (!frame(now)) alert(); return; }
        if (mode==Mode::Menu) {
            if (receiving && now-since>=10000) { menu(Ark::tr("USB timed out","Истекло время ожидания USB")); return; }
            if (autoStart && now-since>=1600) launch();
        } else if (mode==Mode::Wait) {
            if (!os.wifi.connected()) menu(Ark::tr("Connection lost","Связь потеряна"));
            else if (os.clock.synced() && os.weather.state()!=Ark::WeatherState::Loading) fetch(nullptr);
            else if (now-since>40000) menu(Ark::tr("Check Wi-Fi and NTP","Проверьте Wi-Fi и NTP"));
        } else if (mode==Mode::Fetch && store.done.load()) finish();
    }
    void onEvent(const Event& e) override {
        const auto t=e.type;
        if (mode==Mode::Alert) {
            if (t==EventType::Home || t==EventType::Tap || t==EventType::Select) menu();
            return;
        }
        if (mode==Mode::Desktop) { if (!dispatch(e)) alert(); return; }
        if (mode==Mode::Fetch || receiving) return;
        if (mode==Mode::Wifi) {
            if (t==EventType::WifiChanged && os.wifi.connected()) { closeWifi(); return; }
#ifdef ARKOS_STICK
            if (t==EventType::Home && atWifi()) closeWifi();
            else systemApps().onEvent(e);
#else
            if (t==EventType::Home || (t==EventType::Tap && (e.y>=204 || (e.x>=276 && e.y<39)))) closeWifi();
            else if (t==EventType::Down) wifi.press(e.x,e.y);
            else if (t==EventType::Tap) { wifi.unpress(); wifi.tap(e.x,e.y); }
            else if (t==EventType::WifiChanged || t==EventType::PingFinished) wifi.refresh(t);
            else if (t==EventType::Cancel || t==EventType::SwipeLeft || t==EventType::SwipeRight ||
                     t==EventType::SwipeDown || t==EventType::SwipeUp) wifi.unpress();
#endif
            return;
        }
        if (t==EventType::Home) { menu(); return; }
        if (mode==Mode::Wait) return;
        if (t==EventType::WifiChanged) { draw(); return; }
        if (autoStart && t==EventType::Down) { autoStart=false; pressed=-1; return; }
        if (t==EventType::Next || t==EventType::Previous || t==EventType::Select) autoStart=false;
        if (t==EventType::Next || t==EventType::Previous) {
            focus=(focus+count()+(t==EventType::Next?1:-1))%count(); draw();
        } else if (t==EventType::Select) choose(focus);
        else if (t==EventType::Down) pressed=e.y>=top?(e.y-top)/step:-1;
        else if (t==EventType::Tap) {
            int index=pressed; pressed=-1;
            if (index>=0 && index<count() && e.y>=top && (e.y-top)/step==index) choose(index);
            else draw();
        } else if (t==EventType::Cancel || t==EventType::SwipeLeft || t==EventType::SwipeRight ||
                   t==EventType::SwipeDown || t==EventType::SwipeUp) pressed=-1;
    }
};
Installer host;
} // namespace
void openInstaller() { host.reopen(); }
} // namespace Desk
Ark::Desktop& Ark::desktop() { return Desk::host; }

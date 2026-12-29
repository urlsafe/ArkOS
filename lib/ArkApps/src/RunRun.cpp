#include "Runtime.h"
#include "SystemUI.h"
#include "Launcher.h"
#include "Updates.h"
#include <Firmware.h>
#include <Storage.h>

namespace Desk {
using namespace Ark;
namespace {
Runtime runtime;
enum class Record { Empty, Valid, Invalid };
template<class Backend> Record readFrom(const char* key,void* data,size_t n) {
    Backend nv;
    if (!nv.begin("arkui",true,nullptr)) return Record::Empty;
    size_t len=nv.getBytesLength(key);
    bool ok=len==n && nv.getBytes(key,data,n)==n;
    nv.end();
    return !len?Record::Empty:ok?Record::Valid:Record::Invalid;
}
Record read(const char* key,void* data,size_t n) { return readFrom<Records>(key,data,n); }
template<class Backend=Records> bool write(const char* key,const void* data,size_t n) {
    Backend nv;
    if (!nv.begin("arkui",false,nullptr)) return false;
    bool ok=nv.putBytes(key,data,n)==n;
    nv.end(); return ok;
}
int selection(const char* key,int fallback) {
    uint8_t pair[2];
    // Init and protection are device policy, independent of removable media.
    Record record=readFrom<Preferences>(key,pair,sizeof pair);
    if (record==Record::Empty) return fallback;
    return record==Record::Valid && (pair[0]^pair[1])==255 && pair[0]<=2?pair[0]:-1;
}
uint8_t checksum(const Settings& settings) {
    auto p=reinterpret_cast<const uint8_t*>(&settings);
    uint8_t crc=0;
    for (size_t i=0;i<sizeof settings-1;++i) {
        crc^=p[i];
        for (int bit=0;bit<8;++bit) crc=uint8_t((crc<<1)^((crc&128)?7:0));
    }
    return crc;
}
bool valid(const Settings& s) {
    if (s.version!=1 || s.headless>1 || s.disabled>=(1<<Features) || checksum(s)!=s.checksum) return false;
    for (auto& name:s.route) if (name[24] || strspn(name,"abcdefghijklmnopqrstuvwxyz0123456789-")!=strlen(name)) return false;
    return true;
}
class RunRun final : public Init {
    enum class Phase { Welcome, Setup, Done } phase;
    uint32_t start;
public:
    void begin(Desktop& desktop) override {
        Serial.printf("[RunRun] %s %dx%d | %s | %s | I2C: %s\n",desktop.name(),ARK_SCREEN_W,ARK_SCREEN_H,
                      os.audio.outputName(),os.bluetooth.transport(),Boot::sensor());
        uint8_t marker[2];
        if (read("setup",marker,2)==Record::Valid && marker[0]==1 && marker[1]==254) {
            phase=Phase::Done; return;
        }
        Boot::show(Boot::Screen::Hi); start=millis(); phase=Phase::Welcome;
    }
    Progress poll(uint32_t now) override {
        if (phase==Phase::Done) return Progress::Ready;
        if (phase==Phase::Welcome && now-start>=3000) {
            Boot::show(Boot::Screen::Aurora,Ark::tr("Checking files, display and modules...\nWe recommend a microSD card of at least 512 MB for apps and other stored data.","Проверяем файлы, дисплей и модули...\nРекомендуем использовать microsd минимум на 512 мб для приложений и других хранящихся данных"));
            phase=Phase::Setup; start=millis();
            Apps::appearance().load();
            if (!Apps::appearance().save()) return Progress::Failed;
            launcher.scan();
            Serial.printf("[RunRun] indexed %d applications\n",launcher.count());
        } else if (phase==Phase::Setup && now-start>=1400) {
            const uint8_t marker[]={1,254};
            if (!write("setup",marker,2)) return Progress::Failed;
            phase=Phase::Done; return Progress::Ready;
        }
        return Progress::Waiting;
    }
} runRun;
}

Desktop& startup(Desktop& desktop,Init* custom,Protection* alternative) {
    runtime.desk=&desktop; runtime.custom=custom; runtime.alternative=alternative;
    return runtime;
}
bool redirect(Feature feature) {
    const char* id=runtime.settings.route[int(feature)];
    if (*id) {
        int index=launcher.find(id);
        if (index>=0) { launcher.launch(index); return true; }
    }
    return !os.enabled(feature);
}
bool Runtime::select(const char* key,int mode) {
    uint8_t pair[]={uint8_t(mode),uint8_t(~mode)};
    return write<Preferences>(key,pair,2);
}
bool Runtime::configure(const Settings& next) {
    Settings copy=next;
    copy.checksum=checksum(copy);
    if (!valid(copy)) return false;
    Settings last=settings; last.checksum=checksum(last);
    if (!write("last",&last,sizeof last) || !write("services",&copy,sizeof copy)) return false;
    settings=copy; return true;
}
void Runtime::enter(Stage next) {
    stage=next; since=millis();
    using S=Boot::Screen;
    switch (stage) {
        case Stage::InitFault:
            Boot::show(S::InitError,Ark::tr("The init system is faulty. Press BOOT / A for recovery startup.","Ошибка Init. Нажмите BOOT / A для запуска восстановления.")); break;
        case Stage::GuardFault:
            Boot::show(S::ProtectionError,Ark::tr("The security system is broken; you can continue without it, but it will be a major risk. Press BOOT / A to continue once.","Сбой системы защиты. Работать без неё опасно! Нажмите BOOT / A для однократного запуска без защиты.")); break;
        case Stage::NoDesk:
            Boot::show(S::NoDesk,Ark::tr("No Desk selected. Press BOOT / A to continue without a desktop. Connect your PC and open SYA!","Рабочий стол не выбран. Нажмите BOOT / A для запуска без него. Подключите ПК и откройте SYA!")); break;
        case Stage::Search: Boot::show(S::Search); break;
        case Stage::Found: Boot::show(S::Found,Ark::tr("Sya has been found.","Связь с SYA! установлена.")); break;
        case Stage::Missing:
            os.setBrightness(255);
            Boot::show(S::Missing,Ark::tr("SYA! was not found. Check USB and open SYA! on your PC. Retrying automatically.","SYA! не найдена. Проверьте USB и откройте SYA! на ПК. Повторяем поиск.")); break;
        case Stage::Dark: os.display.fillScreen(0); os.setBrightness(0); break;
        case Stage::Maintenance: standby(); break;
        default: break;
    }
}
void Runtime::begin() {
    trial=Firmware::pending();
    guard=selection("guard",1); initMode=selection("init",custom?1:0);
    if (Boot::skipped()) {
        ZsaSH::use(nullptr); guard=0; initMode=0; settings=Settings{};
        ready(); return;
    }
    prepare();
}
void Runtime::prepare() {
    if (guard<0 || (guard==2 && !alternative)) { enter(Stage::GuardFault); return; }
    ZsaSH::use(guard==1?&ZsaSH::standard():guard==2?alternative:nullptr);
    if (!ZsaSH::inspect()) { enter(Stage::GuardFault); return; }
    initialize();
}
void Runtime::initialize() {
    Settings config;
    Record record=read("services",&config,sizeof config);
    if (record!=Record::Empty && (record!=Record::Valid || !valid(config))) {
        if (read("last",&config,sizeof config)!=Record::Valid || !valid(config)) config=Settings{};
        config.checksum=checksum(config);
        if (guard && !write("services",&config,sizeof config)) { enter(Stage::GuardFault); return; }
        Serial.println("[RunRun] recovered module settings");
    }
    settings=config; os.configure(settings.disabled);
    if (initMode<0 || initMode>1 || (initMode && !custom)) { enter(Stage::InitFault); return; }
    init=initMode?custom:&runRun;
    enter(Stage::Starting); init->begin(*desk);
}
void Runtime::ready() {
    launcher.scan();
    if (!Boot::skipped() && (!desk->check() || settings.headless)) { enter(Stage::NoDesk); return; }
    enter(Stage::Desktop); desk->begin();
    if (!Boot::skipped() && os.enabled(Feature::Wifi)) os.wifi.reconnect();
}
void Runtime::onEvent(const Event& event) {
    if (stage==Stage::Desktop) { desk->onEvent(event); return; }
    if (event.type!=EventType::Home && event.type!=EventType::Select) return;
    if (stage==Stage::GuardFault) { guard=0; ZsaSH::use(nullptr); initialize(); }
    else if (stage==Stage::InitFault) {
        if (initMode!=0) { select("init",0); initMode=0; initialize(); }
        else ready();
    } else if (stage==Stage::NoDesk || stage==Stage::Missing) enter(Stage::Search);
}
void Runtime::tick(uint32_t now) {
    if (stage==Stage::Starting) {
        Progress state=init->poll(now);
        if (state==Progress::Ready) ready();
        else if (state==Progress::Failed || now-since>=30000) enter(Stage::InitFault);
        return;
    }
    if (trial && !Boot::skipped()) {
        if (stage==Stage::GuardFault || stage==Stage::InitFault || (stage==Stage::NoDesk && !settings.headless)) {
            Firmware::reject(); return;
        }
        if ((stage==Stage::Desktop && desk->healthy()) || settings.headless) {
            if (now-since>=8000 && Firmware::confirm()) trial=false;
        } else if (now-since>=8000) Firmware::reject();
    }
    if (stage==Stage::GuardFault || stage==Stage::InitFault || stage==Stage::NoDesk) return;
    if (stage==Stage::Search && now-since>=12000) enter(Stage::Missing);
    if (stage==Stage::Found && now-since>=3000) enter(Stage::Dark);
    if (linked && now-heartbeat>=10000) {
        linked=false; abortTransfer();
        if (stage==Stage::Found || stage==Stage::Dark) enter(Stage::Missing);
    }
    serial(now);
    if (stage==Stage::Desktop) {
        desk->tick(millis());
        if (!Boot::skipped() && !trial && !desk->busy()) {
            Updates::poll(desk->name(),guard!=0);
            if (Updates::prompt() && !launcher.active() && desk->canPrompt()) {
                os.wake(); launcher.tools(true);
            }
        }
    }
    if (reset && millis()-resetAt>=250) {
#ifdef ARDUINO_ARCH_ESP32
        ESP.restart();
#endif
    }
}
}

#include "Boot.h"
#include "Storage.h"
#include "Firmware.h"
#include "internal/BootBoard.h"

namespace Ark { namespace Boot {
namespace {
#include "internal/Banners.h"
static_assert(sizeof banners/sizeof *banners==unsigned(Screen::Missing)+1,"missing banner");
constexpr int width=ARK_SCREEN_W, height=ARK_SCREEN_H;

void label(const char* s,int y) {
    int x=(width-Text::columns(s)*6)/2;
    if (Text::extended(s)) { Text::draw(s,x,y,0xffff); return; }
    auto& d=os.display;
    d.setTextColor(0xffff); d.setTextSize(1);
#ifdef ARKOS_STICK
    d.drawString(s,x,y);
#else
    d.setTextDatum(TL_DATUM);
    d.drawString(s,x,y,1);
#endif
}

// Wrap at word boundaries using the built-in 6x8 font. Both displays use the same block grid.
void message(const char* p,int top) {
    constexpr int cols=(width-12)/6;
    char line[2*cols+1];
    while (*p && top<=height-8) {
        int n=Text::bytes(p,cols);
        if (p[n] && p[n]!=' ' && p[n]!='\n') {
            int end=n;
            while (end && p[end]!=' ') --end;
            if (end) n=end;
        }
        memcpy(line,p,n); line[n]=0;
        label(line,top); top+=10; p+=n;
        while (*p==' ') ++p;
        if (*p=='\n') ++p;
    }
}

Screen stage;
uint32_t since, changed, lastPress, sample;
bool raw, down, bypass, bus;
int presses, probe;
const char* configured;
const char* detected;
uint8_t address;
enum class Step { Hardware, Image, Desktop, Done } step;
struct Sensor { uint8_t id; const char* name; };
constexpr Sensor supported[]={{0x58,"BMP280"},{0x60,"BME280"}};
// Read identity registers only. Never configure a module just because it ACKs.
struct Identity { uint8_t addr, reg, expected; const char* name; };
constexpr Identity identities[]={
    {0x68,0x75,0x68,"MPU6050"}, {0x69,0x75,0x68,"MPU6050"},
    {0x68,0x75,0x71,"MPU9250"}, {0x69,0x75,0x71,"MPU9250"},
    {0x18,0x0f,0x33,"LIS3DH family"}, {0x19,0x0f,0x33,"LIS3DH family"},
    {0x53,0x00,0xe5,"ADXL345"}, {0x29,0xc0,0xee,"VL53L0X"},
    {0x57,0xff,0x15,"MAX3010x"}, {0x6a,0x0f,0x69,"LSM6DS3"}, {0x6b,0x0f,0x69,"LSM6DS3"}
};
void identifyModules() {
    if (!Board::openBus()) return;
    for (const auto& part:identities) {
        uint8_t value=0;
        if (Board::present(part.addr) && Board::read(part.addr,part.reg,value) && value==part.expected) {
            if (!configured) configured=part.name;
            Serial.printf("[boot] I2C %02X: %s\n",part.addr,part.name);
        }
    }
    Board::closeBus();
}

void enter(Screen s,const char* body=nullptr) {
    stage=s; presses=0;
    show(s,body);
    since=millis();
}
void safe() {
    enter(Screen::Safe,Ark::tr("Safe mode is loading","Запуск безопасного режима"));
    Board::watch(); sample=since;
}
void nextModule() {
    if (bus) { Board::closeBus(); bus=false; }
    while (probe<2) {
        address=0x76+probe++;
        if (!Board::openBus()) break;
        bus=true;
        if (Board::present(address)) {
            uint8_t id=0;
            detected=nullptr;
            if (Board::read(address,0xd0,id)) {
                for (const auto& entry:supported) if (entry.id==id) detected=entry.name;
            }
            char text[130];
            snprintf(text,sizeof text,Ark::tr("Module detected: %s (0x%02X)\nChecking module configuration...","Обнаружен модуль: %s (0x%02X)\nПроверка настроек модуля..."),
                     detected?detected:Ark::tr("Unknown","Неизвестен"),address);
            enter(Screen::Setup,text);
            return;
        }
        Board::closeBus(); bus=false;
    }
    identifyModules();
    stage=Screen::Ready; // setup complete; poll() hands control to the kernel
}
void configure() {
    // Oversampling x1, normal mode. Never write to devices identified by address alone.
    uint8_t value=0;
    bool ok=detected && Board::write(address,0xf4,0x27) && Board::read(address,0xf4,value) && value==0x27;
    if (ok) {
        configured=detected;
        Serial.printf("[boot] configured %s at 0x%02X\n",configured,address);
        nextModule();
    } else {
        Board::closeBus(); bus=false;
        enter(Screen::SetupError,detected ? Ark::tr("ArkOS could not configure the module. Check wiring and power. The module may still work.\nError code: M02","Ошибка настройки модуля. Проверьте провода и питание. Модуль может работать.\nКод: M02") :
            Ark::tr("Unknown module or unreadable ID. No configuration written. Boot will continue.\nError code: M01","Модуль не определён. Настройки не изменены. Загрузка продолжится.\nКод: M01"));
    }
}
void check(Desktop& desktop) {
    switch (step) {
        case Step::Hardware:
            if (const char* error=Board::hardwareError()) {
                char text[256];
                snprintf(text,sizeof text,Ark::tr("Read more: %s\nError code: 1\nPress twice for SafeMod.","%s\nКод: 1\nДва нажатия для SafeMod."),error);
                enter(Screen::Panic,text);
            } else { Board::verifyImage(); step=Step::Image; }
            break;
        case Step::Image:
            switch (Board::image()) {
                case Board::Image::Pending: break;
                case Board::Image::Invalid: enter(Screen::KernelError,Ark::tr("Read more: Firmware integrity check failed. Reinstall the correct full .bin.\nError code: K01\nPress twice for SafeMod.","Прошивка повреждена. Установите подходящий полный .bin.\nКод: K01\nДва нажатия для SafeMod.")); break;
                case Board::Image::Unavailable: enter(Screen::KernelError,Ark::tr("Read more: Unable to verify firmware. Restart or reinstall the full .bin.\nError code: K02\nPress twice for SafeMod.","Ошибка проверки прошивки. Перезапустите или установите полный .bin.\nКод: K02\nДва нажатия для SafeMod.")); break;
                case Board::Image::Valid: step=Step::Desktop; break;
            }
            break;
        case Step::Desktop:
            step=Step::Done;
            Storage::probe();
            if (Storage::card()) loadLanguage();
            if (!desktop.check()) enter(Screen::DeskError,Ark::tr("Read more: Saved desktop failed validation. Reinstall a compatible .adesk in Installer.\nError code: D01","Оболочка не прошла проверку. Установите совместимый .adesk в Installer.\nКод: D01"));
            break;
        case Step::Done: break;
    }
}
} // namespace

void show(Screen s,const char* body) {
    const auto& art=banners[unsigned(s)];
    const int unit=min(int((width-8)/(2*art.cols)), body ? (height==135?1:2) : 6);
    const int left=(width-int(art.cols)*2*unit)/2;
    const int top=body ? (height==135?7:22) : (height-int(art.rows)*4*unit)/2;
    auto& d=os.display;
#ifndef ARKOS_STICK
    if (d.fontLoaded) d.unloadFont();
#endif
    d.fillScreen(0);
    for (unsigned i=0;i<art.cols*art.rows;++i) {
        char c=art.cells[i];
        if (c==' ') continue;
        int x=left+(i%art.cols)*2*unit, y=top+(i/art.cols)*4*unit;
        d.fillRect(x+(c==']'?unit:0),y+(c=='_'?2*unit:0),
                   (c=='[' || c==']')?unit:2*unit,c=='_'?2*unit:4*unit,0xffff);
    }
    if (body) message(body,top+art.rows*4*unit+(height==135?9:22));
    constexpr const char* names[]={"Check","ArkOS","Kernel error","Desk Error","Panic","SafeMod","Destroyed","Warning","Setting up","Setting error",
        "hi","Setting Aurora","Init error","ZsaSH error","No Desk selected","Searching for SYA!","SYA! connected","SYA! not found"};
    Serial.printf("[boot] %s\n",names[unsigned(s)]);
    if (body) Serial.println(body);
}
void start() {
    configured=nullptr; probe=0; bypass=bus=false; step=Step::Hardware;
    raw=down=Board::pressed(); changed=millis();
    enter(Screen::Check);
}
bool skipped() { return bypass; }
const char* sensor() { return configured?configured:"None"; }

bool poll(Desktop& desktop) {
    const uint32_t now=millis(), elapsed=now-since;
    const bool level=Board::pressed();
    if (level!=raw) { raw=level; changed=now; }
    if (presses && now-lastPress>750) presses=0;
    if (raw!=down && now-changed>=25) {
        down=raw;
        if (down) { ++presses; lastPress=now; }
    }
    switch (stage) {
        case Screen::Check:
            if (presses>=3) {
                bypass=true; Serial.println("[boot] skipped"); enter(Screen::Ready);
            } else if (!presses && !raw && !down) {
                // Flash verification can briefly delay the loop. Allow an early recovery
                // gesture first, and never start another check in the middle of a click.
                if (step==Step::Done && elapsed>=1200) enter(Screen::Ready);
                else if (elapsed>=600) check(desktop);
            }
            break;
        case Screen::KernelError: case Screen::Panic:
            if (presses>=2) safe();
            else if (elapsed>=4000 && Firmware::pending()) Firmware::reject();
            break;
        case Screen::DeskError:
            if (elapsed>=4000 || presses) enter(Screen::Ready);
            break;
        case Screen::Ready:
            if (presses>=2) safe();
            else if (elapsed>=1500 && !presses && !raw && !down) {
                if (!bypass) nextModule();
                return stage==Screen::Ready;
            }
            break;
        case Screen::Setup:
            if (elapsed>=1000) { configure(); return stage==Screen::Ready; }
            break;
        case Screen::SetupError:
            if (elapsed>=3200 || presses) { nextModule(); return stage==Screen::Ready; }
            break;
        case Screen::Safe:
            if (now-sample>=1000) {
                const char* reason=Board::overload();
                if (now-sample>4000) reason=Ark::tr("System response delayed over 4 s.","Система не отвечает более 4 с.");
                if (reason) {
                    char msg[320];
                    snprintf(msg,sizeof msg,Ark::tr("%s\nRestart in SafeMod. If repeated, check power and reinstall trusted firmware.\nError code: S01","%s\nЗапустите SafeMod ещё раз. При повторе проверьте питание и прошивку.\nКод: S01"),reason);
                    enter(Screen::Destroyed,msg);
                } else if (sample==since) {
                    char msg[256];
                    snprintf(msg,sizeof msg,tr("ArkOS " ARKOS_VERSION "  |  Free RAM: %u KiB\nRead-only diagnostics. Desktops, radios and modules are off.\nReset to leave SafeMod.",
                        "ArkOS " ARKOS_VERSION "  |  ОЗУ: %u КиБ\nТолько чтение. Оболочки, связь и модули отключены.\nВыход: сброс платы."),unsigned(os.freeHeap()/1024));
                    show(Screen::Safe,msg);
                }
                sample=now;
            }
            break;
        default: break; // Destroyed stays on screen until hardware reset.
    }
    return false;
}
} }

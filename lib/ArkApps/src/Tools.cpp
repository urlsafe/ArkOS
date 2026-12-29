#include "Tools.h"
#include "Wave.h"
#include "Updates.h"
#include <Firmware.h>
#include <Instruments.h>

namespace Desk { namespace Tools {
using namespace Ark;
namespace {
enum Page { Main, Time, Forecast, Power, Networks, Bluetooth, Modules, Update, Erase, Optical, Off } page;
using S=Updates::State;
constexpr bool small=ARK_SCREEN_H==135;
constexpr int top=small?21:38, step=small?18:33, width=ARK_SCREEN_W;
constexpr int codes[]={0,2,3,45,51,61,71,80,95};
int focus,first,count,pressed,temperature,condition,slot;
uint32_t local, refreshed;
bool automatic;
const char* rows[9];
char info[90], value[70], received[36];
S last;
void notice(const char* msg) { snprintf(info,sizeof info,"%s",msg); }
void report(bool ok) { notice(ok?tr("Saved","Сохранено"):tr("Failed","Ошибка")); }
void enter(Page p) {
    Instruments::stop(); page=p; focus=first=0; pressed=-1; info[0]=0;
    if (p==Time) local=os.clock.now()+os.clock.offsetSeconds();
    if (p==Forecast) {
        temperature=max(-90,min(70,int(os.weather.celsius()))); condition=0;
        for (int i=0;i<9;++i) if (codes[i]<=os.weather.code()) condition=i;
    }
    if (p==Bluetooth) received[0]=0;
    if (p==Networks) slot=0;
}
void add(const char* text) { rows[count++]=text; }
void menu() {
    count=0;
    switch (page) {
    case Main:
        add(tr("Local clock","Местное время")); add(tr("Weather","Погода"));
        add(tr("Power","Питание")); add(tr("Saved Wi-Fi","Сохранённые сети"));
        add("Bluetooth"); add(tr("Hardware tests","Проверка модулей")); add(tr("Update","Обновление")); break;
    case Time:
        snprintf(value,sizeof value,"%02u:%02u    +1 h",unsigned(local/3600%24),unsigned(local/60%60));
        add(value); add("+1 min"); add("-1 min"); add(tr("Save local time","Сохранить время")); add(tr("Automatic / NTP","Автоматически / NTP")); break;
    case Forecast: {
        const char* states[]={tr("Clear","Ясно"),tr("Partly cloudy","Малооблачно"),tr("Overcast","Пасмурно"),tr("Fog","Туман"),tr("Drizzle","Морось"),tr("Rain","Дождь"),tr("Snow","Снег"),tr("Showers","Ливень"),tr("Thunderstorm","Гроза")};
        snprintf(value,sizeof value,"%+d C   +1",temperature); add(value); add("-1 C"); add(states[condition]);
        add(tr("Save offline","Сохранить без сети")); add(tr("Online: GeoJS + Open-Meteo","Из сети: GeoJS + Open-Meteo")); break;
    }
    case Power:
        if (os.idleTimeout()) snprintf(value,sizeof value,tr("Screen off: %u s","Гасить экран: %u с"),unsigned(os.idleTimeout()));
        else strcpy(value,tr("Screen: always on","Экран: всегда включён"));
        add(value); add(tr("Turn off radios","Выключить Wi-Fi и Bluetooth")); add(tr("Sleep...","Сон...")); break;
    case Off: add(tr("Cancel","Отмена")); add(tr("Deep sleep until reset","Глубокий сон до сброса")); break;
    case Networks:
        snprintf(value,sizeof value,tr("Saved network: %d / 4","Номер сети: %d / 4"),slot+1); add(value);
        add(tr("Reconnect","Подключиться снова")); add(tr("Forget all...","Забыть все...")); break;
    case Erase: add(tr("Cancel","Отмена")); add(tr("Delete all Wi-Fi keys","Удалить все ключи Wi-Fi")); break;
    case Bluetooth:
        add(os.bluetooth.transport()); add(tr("Send test message","Отправить сообщение"));
        add(tr("Disconnect client","Отключить клиента")); add(tr("Clear received text","Очистить принятый текст")); break;
    case Modules:
        add(tr("I2C scan","Поиск I2C")); add("GPS / NMEA"); add("nRF24L01 / SPI"); add("CC1101 / SPI");
        add("IR RX / 10 s"); add("IR TX / 38 kHz..."); break;
    case Optical: add(tr("Cancel","Отмена")); add(tr("Send 8 test pulses","Отправить 8 тестовых импульсов")); break;
    case Update:
        last=Updates::state();
#ifdef ARKOS_CUSTOM_BOARD
        notice(tr("Custom build: use SYA!","Своя сборка: через SYA!"));
#else
        if (!Firmware::dual()) notice(tr("USB only: use BinInstaller","Только USB: откройте BinInstaller"));
        else if (last==S::Offered) {
            add(tr("Later","Позже")); add(tr("Install via Wi-Fi","Установить по Wi-Fi"));
            notice(Updates::version()); return;
        } else if (last==S::Writing || last==S::Complete) {
            snprintf(info,sizeof info,tr("Keep power on: %u%%","Не выключайте: %u%%"),Updates::percent()); return;
        } else if (last==S::Checking) notice(tr("Checking...","Проверка..."));
        else {
            add(tr("Check now","Проверить сейчас"));
            notice(last==S::Failed?tr("Update failed","Ошибка обновления"):last==S::Current?tr("Up to date","Уже обновлено"):tr("Requires Wi-Fi, NTP and ZsaSH","Нужны Wi-Fi, NTP и ZsaSH"));
        }
        break;
#endif
    }
    add(page==Main?tr("Close","Закрыть"):tr("Back","Назад"));
}
bool back() {
    Instruments::stop();
    if (page==Update) Updates::dismiss();
    if (page==Main || automatic) return false;
    enter(Main); draw(); return true;
}
bool select(int i) {
    if (i==count-1 && !(page==Update && last==S::Offered)) return back();
    info[0]=0;
    switch (page) {
    case Main: enter(Page(i+1)); break;
    case Time:
        if (i<3) local=local/86400*86400+(local%86400+(i==0?3600:i==1?60:86340))%86400;
        else report(os.clock.setLocal(i==3?local-local%60:0));
        break;
    case Forecast:
        if (i<2) temperature=max(-90,min(70,temperature+(i?-1:1)));
        else if (i==2) condition=(condition+1)%9;
        else report(os.weather.setLocal(temperature,i==3?codes[condition]:-1));
        break;
    case Power:
        if (i==0) { auto t=os.idleTimeout(); os.idleTimeout(!t?30:t==30?60:t==60?300:0); }
        else if (i==1) { os.bluetooth.stop(); os.wifi.disconnect(); }
        else enter(Off);
        break;
    case Off:
#ifdef ARDUINO_ARCH_ESP32
        if (i==1) { os.bluetooth.stop(); os.wifi.disconnect(); os.setBrightness(0); esp_deep_sleep_start(); }
#endif
        enter(Power); break;
    case Networks:
        if (!i) slot=(slot+1)%4;
        else if (i==1) {
            os.wifi.disconnect();
            notice(os.wifi.reconnect(slot)?tr("Connecting...","Подключение..."):tr("No usable entry","Нет доступной записи"));
        } else enter(Erase);
        break;
    case Erase: enter(Networks); if (i) report(os.wifi.forget()); break;
    case Bluetooth: {
        auto& bt=os.bluetooth;
        static const uint8_t hello[]="ArkOS UART test\r\n";
        if (!i) { if (bt.enabled()) bt.stop(); else bt.start(); }
        if (i==1) notice(bt.write(hello,sizeof hello-1)==sizeof hello-1?"TX OK":"TX --");
        else if (i==2) bt.disconnect();
        else if (i==3) received[0]=0;
        break;
    }
    case Modules: if (i==5) enter(Optical); else Instruments::run(Instruments::Test(i)); break;
    case Optical: enter(Modules); if (i) Instruments::run(Instruments::Test::InfraredOut); break;
    case Update:
        if (last==S::Offered) { if (!i) return back(); Updates::accept(); }
        else Updates::check();
        focus=0; break;
    }
    draw(); return true;
}
void footer() {
    if (page==Modules) notice(Instruments::result());
    if (page==Bluetooth && !*info) notice(!os.bluetooth.enabled()?tr("Off","Выкл."):!os.bluetooth.connected()?tr("Listening","Ожидание"):*received?received:tr("Connected","Подключено"));
    if (page==Networks && os.wifi.connected()) notice(os.wifi.saved()?tr("Connected / saved","Подключено / сохранено"):tr("Connected / RAM only","Подключено / только в памяти"));
    if (page==Power) {
        int b=os.battery();
        if (b>=0) snprintf(info,sizeof info,tr("Battery: %d%%","Батарея: %d%%"),b);
        else notice(tr("Battery unavailable","Нет данных о батарее"));
    }
#ifdef ARKOS_INSTALLER
    if (Wave::enabled()) { Wave::footer(info); return; }
#endif
    os.display.fillRect(0,ARK_SCREEN_H-19,width,19,0x0884);
    Text::draw(info,7,ARK_SCREEN_H-14,0x47d9);
}
}
void open(bool update) { automatic=update; enter(update?Update:Main); }
void draw() {
    menu(); pressed=-1; refreshed=millis();
#ifdef ARKOS_INSTALLER
    if (Wave::enabled()) {
        Wave::header(page==Update && last==S::Offered?"+New Version!+":tr("< Tools","< Сервис"));
        Wave::choices(rows,count,focus); footer(); return;
    }
#endif
    auto& d=os.display;
    d.fillScreen(0x0884);
    Text::draw(page==Update && last==S::Offered?"+-- New Version! --+":tr("Tools","Сервис"),8,small?6:11,0xffff,small?1:2);
    if (count) Text::draw("<",width-26,small?6:11,0xffff,small?1:2);
    for (int i=first;i<min(count,first+5);++i) {
        int y=top+(i-first)*step;
        d.fillRoundRect(5,y,width-10,step-2,4,i==focus?0x47d9:0x19ca);
        Text::draw(rows[i],12,y+step/2-5,i==focus?0x0884:0xffff,1,!small);
    }
    if (count>5) notice(tr("Swipe up / down or press B","Свайп вверх / вниз или B"));
    footer();
}
void tick(uint32_t now) {
#ifdef ARKOS_INSTALLER
    if (Wave::enabled()) Wave::clockTick(now);
#endif
    if (page==Modules) Instruments::poll(now);
    if (page==Bluetooth && os.bluetooth.connected()) {
        for (int i=0;i<32 && os.bluetooth.available();++i) {
            int c=os.bluetooth.read(); if (c<0) break;
            size_t n=strlen(received);
            if (n==sizeof received-1) { memmove(received,received+1,n); --n; }
            received[n]=c>=32 && c<127?char(c):'.'; received[n+1]=0;
        }
    }
    if (now-refreshed<400) return;
    refreshed=now;
    if (page==Update) {
        if (last!=Updates::state()) { focus=first=0; draw(); }
        else if (last==S::Writing) { menu(); footer(); }
    } else if (page==Bluetooth || page==Modules || page==Networks) {
        if (page==Bluetooth) info[0]=0;
        footer();
    }
}
bool event(const Event& e) {
    using E=EventType;
    if (!count || Updates::state()==S::Writing || Updates::state()==S::Complete) return true;
#ifdef ARKOS_INSTALLER
    if (Wave::enabled()) {
        int a=Wave::action(e,pressed);
        if (a==-2) return back();
        if (a==2) return select(focus);
        if (a) { focus=(focus+count+a)%count; draw(); }
        return true;
    }
#endif
    if (e.type==E::Home || e.type==E::SwipeRight) return back();
    if (e.type==E::Select) return select(focus);
    if (e.type==E::Next || e.type==E::Previous || e.type==E::SwipeDown || e.type==E::SwipeUp) {
        focus=(focus+count+((e.type==E::Next || e.type==E::SwipeUp)?1:-1))%count;
        first=max(0,min(focus,min(count-5,focus-4>first?focus-4:first))); draw();
    } else if (e.type==E::Down || e.type==E::Tap) {
        int hit=e.y<top?(e.x>=width-48?-2:-1):e.y<top+5*step?first+(e.y-top)/step:-1;
        if (e.type==E::Down) pressed=hit;
        else if (pressed==hit) {
            pressed=-1;
            if (hit==-2) return back();
            if (hit>=0 && hit<count) return select(hit);
        }
    } else if (e.type==E::Cancel) pressed=-1;
    return true;
}
} }

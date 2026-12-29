#ifdef ARKOS_INSTALLER
#include "Wave.h"
#include "ArkKeyboard.h"
#include "Launcher.h"
#include "RunRun.h"
#include "SystemUI.h"
#include <Storage.h>

namespace Desk { namespace Wave {
using namespace Ark;
namespace {
constexpr int w=ARK_SCREEN_W,h=ARK_SCREEN_H, cx=w/2,cy=(h+20)/2;
constexpr bool small=h==135;
constexpr int half=small?15:26, adjacent=small?34:62;
constexpr uint16_t paper=0xffdf,ink=0x1082,grey=0x4a6a;
enum View { Home, Settings, Wifi, Bluetooth, Speaker, Mic, Weather, About, Appearance, Networks, SSID, Password } page;
int index=0,pressed=-1,count=0,previous=0;
int row=0,col=-1;
bool caps=false,symbols=false,picked=false;
char ssid[33]{},pass[65]{},summary[96]{},value[80]{};
const char* rows[19];
uint32_t updated=0;
constexpr int fieldY=small?26:32,fieldH=small?17:31,keysY=fieldY+fieldH+(small?5:9);
constexpr int keyH=(h-keysY-6)/5, keyW=(w-20)/10;
bool editing() { return page==SSID || page==Password; }
void box(int x,int y,int width,int height,int radius,uint16_t edge=ink,uint16_t fill=paper) {
    os.display.fillRoundRect(x,y,width,height,radius,edge);
    os.display.fillRoundRect(x+1,y+1,width-2,height-2,radius-1,fill);
}
void label(const char* text,int x,int y,int width,uint16_t color=ink,bool large=false) {
    int n=Text::columns(text);
    int scale=large && n*12<=width?2:1;
    if (n*6>width) {
        char clipped[104]{};
        int bytes=Text::bytes(text,width/6-2);
        memcpy(clipped,text,bytes); strcpy(clipped+bytes,"..");
        Text::draw(clipped,x-(width/6)*3,y-4,color); return;
    }
    Text::draw(text,x-n*3*scale,y-4*scale,color,scale);
}
void clock() {
    char t[12],b[10]="--";
    os.clock.secondsStr(t,sizeof t);
    int battery=os.battery();
    if (battery>=0) snprintf(b,sizeof b,"%d%%",battery);
    os.display.fillRect(14,6,52,11,paper); Text::draw(t,16,8,ink);
    os.display.fillRect(w-51,6,35,11,paper); label(b,w-33,12,32);
    updated=millis();
}
int hit(int x,int y) {
    if (y<23) return x>71 && x<w-55?-2:0;
    if (x>w-52) return y>=cy?1:-1;
    if (y<cy-half) return -1;
    if (y>=cy+half) return 1;
    return 2;
}
int keyHit(int x,int y) {
    if (y<23 && x>71 && x<w-55) return -2;
    if (y<keysY || y>=keysY+keyH*5 || x<10 || x>=10+keyW*10) return -1;
    int r=(y-keysY)/keyH;
    return r*10+(x-10)/(r==4?2*keyW:keyW);
}
void keyboard() {
    const bool secret=page==Password;
    box(9,fieldY,w-18,fieldH,5);
    const char* s=secret?pass:ssid;
    char mask[40]{};
    if (!*s) s=secret?tr("Enter Wi-Fi password","Введите пароль Wi-Fi"):tr("Enter network name","Введите название сети");
    else if (secret) {
        int n=strlen(pass); snprintf(mask,sizeof mask,"%.*s (%d)",min(24,n),"************************",n); s=mask;
    }
    Text::draw(s,17,fieldY+fieldH/2-4,ink);
    box(6,keysY-4,w-12,keyH*5+8,small?8:14);
    const char* actions[]={caps?"abc":"ABC",symbols?"abc":"!@#",tr("Space","Пробел"),tr("Del","Удал."),secret?tr("Join","Войти"):tr("Next","Далее")};
    for (int r=0;r<5;++r) for (int c=0;c<(r==4?5:10);++c) {
        int width=r==4?keyW*2:keyW,x=10+c*width,y=keysY+r*keyH;
        bool hot=small?(r==row && (col<0 || c==col)):pressed==r*10+c;
        char key[]={r==4?' ':Apps::layout(caps,symbols)[r*10+c],0};
        box(x+1,y+1,width-2,keyH-2,small?3:6,hot?ink:grey,hot?ink:paper);
        label(r==4?actions[c]:key,x+width/2,y+keyH/2,width-4,hot?paper:ink,!small && r!=4);
    }
}
void go(View next) {
    if (page==Mic) os.audio.monitor(false);
    if (next!=Password) memset(pass,0,sizeof pass);
    if (next!=Password && next!=SSID) memset(ssid,0,sizeof ssid);
    page=next; index=next==Settings?previous:0; row=0; col=pressed=-1; caps=symbols=false;
    draw();
}
void edit(int r,int c) {
    char* text=page==Password?pass:ssid;
    size_t n=strlen(text);
    if (r<4 || c==2) {
        if (n<(page==Password?64:32)) { text[n]=r<4?Apps::layout(caps,symbols)[r*10+c]:' '; text[n+1]=0; }
    } else if (!c) { caps=!caps; symbols=false; }
    else if (c==1) { symbols=!symbols; caps=false; }
    else if (c==3) { if (n) text[n-1]=0; }
    else if (page==Password) {
        bool ok=os.wifi.connect(ssid,pass); go(Wifi);
        if (!ok) footer(tr("Cannot connect","Ошибка подключения"));
        return;
    } else if (n) { go(Password); return; }
    col=-1; keyboard();
}
void add(const char* item) { rows[count++]=item; }
void select() {
    auto& look=Apps::appearance(); auto& wifi=os.wifi;
    switch (page) {
    case Settings: {
        const View list[]={Wifi,Bluetooth,Speaker,Mic,Weather,Appearance,About};
        previous=index;
        if (index==7) { launcher.tools(); return; }
        if (index==8) { close(); openInstaller(); return; }
        if (index<5 && redirect(Feature(index))) {
            if (!launcher.active()) footer(tr("Disabled in SYA!","Отключено в SYA!"));
            return;
        }
        go(list[index]); return;
    }
    case Wifi:
        if (index) wifi.ping(wifi.gateway());
        else if (wifi.connected() || wifi.state()==WifiState::Connecting) wifi.disconnect();
        else { wifi.scan(); go(Networks); return; }
        break;
    case Networks:
        if (index==wifi.count()) { wifi.scan(); index=0; break; }
        picked=index<wifi.count();
        if (picked) strcpy(ssid,wifi.network(index));
        else if (wifi.state()==WifiState::Scanning) wifi.disconnect();
        go(picked?Password:SSID); return;
    case Bluetooth:
        if (index) { launcher.tools(); return; }
        if (os.bluetooth.enabled()) os.bluetooth.stop(); else os.bluetooth.start(); break;
    case Speaker:
        if (!index) os.audio.beep(); else os.audio.setVolume(int(os.audio.volume())+(index==1?10:-10)); break;
    case Mic: os.audio.monitor(!os.audio.listening()); break;
    case Weather:
        if (index) { launcher.tools(); return; }
        if (wifi.connected()) os.weather.refresh(); else if (!redirect(Feature::Wifi)) { go(Wifi); return; }
        break;
    case Appearance:
        if (!index) { if (!setRussian(!russian())) { footer(tr("Save failed","Ошибка записи")); return; } }
        else {
            if (index==1) { look.light=(look.light+1)%5; look.applyLight(); }
            if (index==2) look.theme=(look.theme+1)%3;
            if (index==3) look.widgets=!look.widgets;
            if (!look.save()) { footer(tr("Save failed","Ошибка записи")); return; }
        }
        break;
    case About: go(Settings); return;
    default: return;
    }
    draw();
}
}
bool enabled() { return !strcmp(active.id,"easywave"); }
void header(const char* title) {
    auto& d=os.display;
    d.fillScreen(ink); d.fillRoundRect(1,1,w-2,h-2,12,paper);
    box(10,4,60,15,5); box(w-54,4,42,15,4); d.fillRect(w-11,9,3,6,ink);
    d.drawLine(1,22,w-2,22,ink); clock();
    label(title,cx+5,12,w-148,grey);
}
void clockTick(uint32_t now) { if (now-updated>=500) clock(); }
void footer(const char* message) {
    os.display.fillRect(8,h-14,w-16,10,paper);
    if (message) label(message,cx,h-9,w-18,grey);
}
void choices(const char* const* list,int n,int focus,const char* msg) {
    if (n) {
        int width=small?134:180;
        if (n>1) for (int dir:{-1,1}) {
            int y=cy+dir*adjacent,dy=small?8:14;
            box(cx-width/2,y-dy,width,dy*2,5,grey);
            label(list[(focus+dir+n)%n],cx,y,width-8,grey);
        }
        width=small?156:204;
        box(cx-width/2,cy-half,width,half*2,small?6:11);
        label(list[focus],cx,cy,width-8,ink,!small);
        if (n>1) for (int i=0;i<2;++i) {
            int x=w-34+i*13,d=i?-1:1,span=small?14:21,y=cy-d*span;
            os.display.drawLine(x,y,x,cy+d*span,ink);
            for (int side:{-1,1}) os.display.drawLine(x,y,x+5*side,y+d*10,ink);
        }
    }
    footer(msg);
}
int action(const Event& e,int& down) {
    using E=EventType;
    if (e.type==E::Down) { down=hit(e.x,e.y); return 0; }
    if (e.type==E::Tap) { int a=hit(e.x,e.y),old=down; down=0; return old==a?a:0; }
    if (e.type==E::Cancel) down=0;
    if (e.type==E::Home || e.type==E::SwipeRight) return -2;
    if (e.type==E::Select) return 2;
    if (e.type==E::Next || e.type==E::SwipeUp) return 1;
    if (e.type==E::Previous || e.type==E::SwipeDown) return -1;
    return 0;
}
void open(int screen) { previous=0; go(View(screen)); }
void close() { if (page==Mic) os.audio.monitor(false); memset(pass,0,sizeof pass); memset(ssid,0,sizeof ssid); page=Home; }
void draw() {
    if (page==Home) return;
    const char* titles[]={"",tr("Settings","Настройки"),"Wi-Fi","Bluetooth",tr("Speaker","Динамик"),tr("Mic","Микрофон"),tr("Weather","Погода"),"ArkOS",tr("Appearance","Оформление"),"Wi-Fi","SSID",tr("Password","Пароль")};
    char title[58]; snprintf(title,sizeof title,"<  %s",titles[page]); header(title);
    pressed=editing()?-1:0;
    if (editing()) { keyboard(); return; }
    auto& wifi=os.wifi; auto& look=Apps::appearance();
    const char* msg=nullptr; count=0;
    switch (page) {
    case Settings:
        add(tr("Connect Wi-Fi","Настроить Wi-Fi")); add("Bluetooth"); add(titles[Speaker]); add(titles[Mic]); add(titles[Weather]); add(titles[Appearance]);
        add(tr("About ArkOS","Об ArkOS")); add(tr("Tools","Сервис")); add(tr("Desktops","Оболочки")); break;
    case Wifi:
        add(wifi.connected()?tr("Disconnect","Отключить"):wifi.state()==WifiState::Connecting?tr("Cancel","Отмена"):tr("Connect Wi-Fi","Подключить Wi-Fi"));
        if (wifi.connected()) {
            add(tr("Ping gateway","Проверить шлюз"));
            snprintf(summary,sizeof summary,"%s / %ld dBm",wifi.ip().toString().c_str(),long(wifi.rssi())); msg=summary;
            if (wifi.pingState()==PingState::Reply) snprintf(summary,sizeof summary,"Ping: %lu ms",(unsigned long)wifi.pingMs());
            if (wifi.pingState()==PingState::Timeout) msg=tr("Timeout","Время истекло");
        } else msg=wifi.state()==WifiState::Connecting?tr("Connecting...","Подключение..."):wifi.state()==WifiState::Failed || wifi.state()==WifiState::TimedOut?tr("Connection failed","Ошибка подключения"):tr("Offline","Нет связи");
        break;
    case Networks:
        for (int i=0;i<wifi.count();++i) add(wifi.network(i));
        add(tr("Scan again","Повторить поиск")); add(tr("Hidden network","Скрытая сеть"));
        if (!wifi.count()) msg=wifi.state()==WifiState::Scanning?tr("Scanning...","Поиск..."):tr("No networks found","Сетей нет");
        break;
    case Bluetooth:
        add(os.bluetooth.enabled()?tr("Turn off","Выключить"):tr("Turn on","Включить")); add(tr("Tools","Сервис"));
        msg=os.bluetooth.connected()?tr("Connected","Подключено"):os.bluetooth.transport(); break;
    case Speaker:
        add(tr("Play test tone","Проверить звук")); add("+ 10%"); add("- 10%");
        snprintf(summary,sizeof summary,"%s  %u%%",os.audio.outputName(),os.audio.volume()); msg=summary; break;
    case Mic: add(os.audio.listening()?tr("Stop","Стоп"):tr("Start meter","Уровень сигнала")); msg=os.audio.inputName(); break;
    case Weather:
        add(wifi.connected()?tr("Refresh","Обновить"):"Wi-Fi"); add(tr("Tools","Сервис")); os.weather.summary(summary,sizeof summary); msg=summary; break;
    case Appearance:
        add(russian()?"Язык: RUS":"Language: ENG");
        snprintf(value,sizeof value,tr("Brightness: %u%%","Яркость: %u%%"),look.brightnessPercent()); add(value);
        add(look.themeName()); add(look.widgets?tr("Widgets: on","Виджеты: вкл."):tr("Widgets: off","Виджеты: выкл.")); break;
    case About: add("ArkOS " ARKOS_VERSION); msg=Storage::name(); break;
    default: return;
    }
    index%=count; choices(rows,count,index,msg);
}
void tick(uint32_t now) {
    if (now-updated>=500 && page==Mic && os.audio.listening()) {
        snprintf(summary,sizeof summary,"%s: %d%%",os.audio.inputName(),os.audio.level()); footer(summary);
    }
    clockTick(now);
}
bool event(const Event& e) {
    using E=EventType;
    if ((e.type==E::WifiChanged && (page==Wifi || page==Networks || page==Weather)) ||
        (page==Weather && e.type==E::WeatherChanged) || (page==Wifi && e.type==E::PingFinished) ||
        (page==Bluetooth && e.type==E::BluetoothChanged)) { draw(); return true; }
    int a=0;
    if (editing() && (e.type==E::Down || e.type==E::Tap || e.type==E::Cancel)) {
        int k=keyHit(e.x,e.y);
        if (e.type==E::Down) { pressed=k; keyboard(); return true; }
        int old=pressed; pressed=-1;
        if (e.type!=E::Tap || k!=old || k==-1) { keyboard(); return true; }
        if (k>=0) { edit(k/10,k%10); return true; }
        a=-2;
    } else a=action(e,pressed);
    if (!a) return true;
    if (a==-2) {
        if (editing() && col>=0) { col=-1; keyboard(); }
        else if (page==Password) go(picked?Networks:SSID);
        else if (page==SSID || page==Networks) go(Wifi);
        else if (page==Settings) { close(); return false; }
        else go(Settings);
    } else if (editing()) {
        if (!small) return true;
        if (a==2 && col>=0) edit(row,col);
        else {
            if (a==2) col=0;
            else if (col<0) row=(row+a+5)%5;
            else { int n=row==4?5:10; col=(col+a+n)%n; }
            keyboard();
        }
    } else if (a==2) select();
    else { index=(index+count+a)%count; draw(); }
    return true;
}
} }
#endif

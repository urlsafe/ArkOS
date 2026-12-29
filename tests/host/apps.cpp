#include <ArkOS.h>
#include <internal/Touch.h>
#include <WiFi.h>
#include <esp_http_client.h>
#include <ArkKeyboard.h>
#include <set>
#include <Preferences.h>
using namespace Ark;
void ArkTouch::begin() {}
TouchEvent ArkTouch::poll(int16_t&,int16_t&) {return TouchEvent::None;}
void tick(unsigned delta=4) {ms+=delta; os.loop();}
void tap(int16_t x,int16_t y,int dx=0) {
    desktop().onEvent({EventType::Down,x,y});
    tick(42);
    desktop().onEvent({EventType::Tap,int16_t(x+dx),y});
    tick(20);
}
int main() {
    os.begin(desktop());
    auto& d=os.display;
    auto networks=[] {tap(298,222); tap(85,60); tap(160,170);};
    auto open=[&] {networks(); tap(155,181);};
    auto field=[&] {return d.at(66,20);};
    auto next=[] {tap(288,184);};
    auto back=[] {tap(30,20);};
    auto home=[] {tap(160,222);};
    networks(); assert(os.wifi.count()==2 && d.at(160,60)=="Ark Lab");
    tap(160,60); assert(d.at(12,20)=="< Key"); tap(16,88); next();
    assert(WiFi.network=="Ark Lab" && WiFi.password=="q"); os.wifi.disconnect(); home();
    open(); next(); assert(d.at(12,20)=="SSID");
    tap(30,88,5); // release inside the neighbouring key
    assert(field()=="q");
    desktop().onEvent({EventType::Down,20,12});
    desktop().onEvent({EventType::SwipeDown,20,12});
    assert(d.at(14,20)=="Notifications");
    desktop().onEvent({EventType::SwipeUp,60,200});
    assert(d.at(12,20)=="SSID" && field()=="q");
    desktop().onEvent({EventType::Tap,20,12}); assert(field()=="q");
    for (int i=0;i<100;i++) {
        next(); assert(d.at(12,20)=="< Key" && d.at(288,184)=="Join");
        tap(144,88); assert(field()=="*  (1)");
        tap(224,184); assert(field()=="Blank for open Wi-Fi");
        back(); assert(field()=="q" && d.at(288,184)=="Next");
    }
    tap(224,184);
    std::set<char> chars={' '};
    for (int layout=0;layout<3;layout++) {
        if (layout) tap(layout==1?32:96,184);
        const char* keys=Apps::layout(layout==1,layout==2);
        assert(strlen(keys)==40);
        for (int i=0;i<40;i++) {
            chars.insert(keys[i]);
            tap(16+32*(i%10),56+32*(i/10));
            assert(field()==std::string(1,keys[i]));
            tap(224,184);
        }
    }
    assert(chars.size()==95 && *chars.begin()==' ' && *chars.rbegin()=='~');
    tap(96,184); tap(160,184); assert(field()==" "); tap(224,184);
    for (int i=0;i<33;i++) tap(16,88);
    next(); for (int i=0;i<65;i++) tap(144,88);
    assert(field()=="****************  (64)");
    back(); next(); assert(field()=="****************  (64)");
    next(); assert(WiFi.network==String(32,'q') && WiFi.password==String(64,'t'));
    WiFi.link=WL_CONNECTED; tick(100); assert(queuedTask);
    home(); queuedTask(nullptr); tick(); assert(d.at(12,141)=="-1.5 C  Snow");
    tap(298,222); tap(75,142); assert(d.at(14,20)=="Time & weather" && d.at(160,92).find("UTC+05:30")!=String::npos);
    assert(os.wifi.disconnect()); tick(); home(); open();
    tap(16,88); next(); tap(16,88); home(); open();
    assert(field()=="Network name"); tap(48,88); next(); assert(field()=="Blank for open Wi-Fi");
    next(); assert(WiFi.network=="w" && WiFi.password.empty());
    home(); tap(298,222); tap(222,145); tap(75,65);
    const auto look=savedUI["look"]; assert(look.size()==3 && !russian());
    tap(245,65); assert(russian() && savedUI["look"]==look);
    loadLanguage(); assert(russian() && strcmp(os.weather.conditions(),"Снег")==0);
    assert(Text::columns("Ёж + ёж")==7 && Text::bytes("Юля",2)==4);
    flashFull=true; tap(245,65); assert(russian()); flashFull=false;
    tap(245,65); assert(!russian() && d.at(14,20)=="Appearance");
    savedUI["lang"]="broken"; loadLanguage(); assert(!russian());
    puts("PASS: Wi-Fi, weather, UTC offset, ENG/RUS persistence and failed saves");
}

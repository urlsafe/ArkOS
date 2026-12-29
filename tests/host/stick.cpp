#include <ArkOS.h>
#include <M5Unified.h>
#include <WiFi.h>
using namespace Ark;
void tick(unsigned dt=50) {ms+=dt; os.loop();}
void A() {M5.BtnA.click=true; tick();}
void B() {M5.BtnB.click=true; tick();}
void holdB() {M5.BtnB.hold=true; tick();}
void holdA() {M5.BtnA.hold=true; tick();}
int main() {
    os.begin(desktop());
    auto& lcd=os.display;
    assert(lcd.at()=="MA" && lcd.brightness==255);
    int before=lcd.pixels;
    B(); assert(lcd.clears==1 && lcd.pixels-before==2*75*24);
    A(); assert(lcd.at()=="Settings");
    holdB(); A(); assert(lcd.at(10,58)=="This is test!"); A();
    B(); A(); B(); B(); A(); assert(lcd.at()=="Speaker");
    A(); assert(M5.Speaker.enabled); tick(200); assert(!M5.Speaker.enabled);
    holdB(); A(); assert(os.audio.volume()==40);
    holdA(); B(); B(); B(); A(); assert(lcd.at()=="Microphone");
    A(); tick(); assert(M5.Mic.enabled && os.audio.level()==50);
    holdA(); assert(!M5.Mic.enabled && !os.audio.listening());
    A(); assert(lcd.at()=="Wi-Fi");
    A(); tick(); assert(lcd.at()=="Choose Wi-Fi"); A(); assert(lcd.at()=="Key"); holdA();
    holdB(); A(); assert(lcd.at()=="SSID"); const int clears=lcd.clears;
    B(); A(); B(); before=lcd.pixels; holdB(); assert(lcd.pixels-before==2*22*17);
    A(); assert(lcd.at(40,6)=="q" && lcd.clears==clears);
    holdB(); holdB(); A(); holdB(); A(); assert(lcd.at()=="Key");
    A(); B(); A(); assert(lcd.at(40,6)=="* (1)");
    holdA(); assert(lcd.at()=="SSID" && lcd.at(40,6)=="q");
    holdB(); A(); holdB(); A(); assert(lcd.at(40,6)=="* (1)");
    holdB(); A(); holdB(); A(); assert(WiFi.network=="q" && WiFi.password=="2");
    WiFi.link=WL_CONNECTED; tick(150); assert(lcd.at(10,28)=="Connected");
    A(); holdA(); B(); B(); B(); B(); A(); assert(lcd.at()=="Time & weather");
    holdA(); holdB(); holdB(); A(); assert(lcd.at()=="Appearance");
    B(); A(); assert(lcd.brightness==51);
    B(); B(); A(); loadLanguage(); assert(russian());
    A(); assert(!russian() && lcd.at()=="Appearance");
    holdA(); holdA(); B(); B(); A(); assert(lcd.at(8,8)=="Notifications"); A(); assert(lcd.at()=="MA");
    puts("PASS: Stick 240x135 layout, A/B clicks and holds, apps, speaker, mic, masked Wi-Fi keyboard");
}

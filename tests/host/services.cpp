#include <ArkOS.h>
#include <Instruments.h>
#include <internal/Touch.h>
#include <WiFi.h>
#include <esp_http_client.h>
#include <fstream>
using namespace Ark;
extern bool sounding;
void ArkTouch::begin() {}
TouchEvent ArkTouch::poll(int16_t&,int16_t&) {return TouchEvent::None;}
struct Desk : Desktop {
    const char* name() const override {return "services";}
    void begin() override {}
} desk;
void tick(unsigned dt=100) { ms+=dt; os.loop(); }
void runTask() {assert(queuedTask); queuedTask(nullptr); tick();}
int main(int argc, char** argv) {
    os.begin(desk);
    auto& audio=os.audio;
    audio.setVolume(-5); assert(!audio.beep() && !audio.volume());
    audio.setVolume(110); assert(audio.volume()==100 && !audio.beep(0));
    ms=UINT32_MAX-50;
    assert(audio.beep() && sounding); tick(); assert(sounding); tick(); assert(!sounding);
    assert(audio.beep() && audio.monitor(true) && !sounding && !audio.beep());
    tick(); assert(audio.listening() && audio.level()==50);
    assert(audio.monitor(false) && audio.level()==0);
    auto& w=os.weather;
    auto join=[] {assert(os.wifi.connect("test")); WiFi.link=WL_CONNECTED; tick();};
    assert(!w.refresh()); join();
    assert(ntpRequests==1 && w.state()==WeatherState::Loading && !w.refresh());
    assert(os.wifi.disconnect()); tick(); runTask();
    assert(w.state()==WeatherState::Offline && !w.valid());
    join(); runTask();
    assert(w.state()==WeatherState::Current && w.valid() && w.celsius()==-1.5);
    assert(os.clock.offsetSeconds()==19800 && !strcmp(w.conditions(),"Snow"));
    std::string good=weather;
    weather=std::string(2048,' '); tick(1800000); runTask();
    assert(w.state()==WeatherState::Failed && w.valid());
    weather="{}"; tick(60000); runTask(); assert(w.state()==WeatherState::Failed);
    weather=good;
    auto fail=[] {
        auto& weather=os.weather;
        assert(weather.refresh()); tick(); runTask();
        assert(weather.state()==WeatherState::Failed && weather.valid() && weather.celsius()==-1.5);
    };
    transport=ESP_FAIL; fail(); transport=ESP_OK;
    httpStatus=403; fail(); httpStatus=200;
    const auto location=geo;
    geo=R"({"latitude":"NaN","longitude":0})"; fail();
    geo=R"({"latitude":91,"longitude":181})"; fail();
    geo=location;
    weather=good; assert(w.refresh()); tick(); runTask(); assert(w.state()==WeatherState::Current);
    puts("PASS: DAC, mic, NTP request, stale responses, UTC offset, retry, HTTP and transport failures, invalid and oversized JSON");
    if (argc==3) {
        std::ifstream loc(argv[1]), cur(argv[2]);
        assert(loc && cur);
        getline(loc,geo,'\0'); getline(cur,weather,'\0');
        assert(w.refresh()); tick(); runTask(); assert(w.state()==WeatherState::Current);
        char s[60]; w.summary(s,sizeof s);
        printf("PASS: captured GeoJS and Open-Meteo responses: %s, offset %d\n",s,int(os.clock.offsetSeconds()));
    }
    assert(!w.setLocal(99,0) && !w.setLocal(-8,100));
    assert(w.setLocal(-8,71) && !w.refresh());
    tick(1900000); assert(w.manual() && w.celsius()==-8 && std::string(w.conditions())=="Snow");
    assert(w.setLocal(0,-1) && !w.manual());
    char text[64];
    assert(!os.clock.setLocal(123) && os.clock.setLocal(1704067200+86399));
    os.clock.secondsStr(text,sizeof text); assert(!strcmp(text,"23:59:59"));
    tick(1000); os.clock.secondsStr(text,sizeof text); assert(!strcmp(text,"00:00:00"));
    assert(os.clock.manual() && !os.clock.offsetSeconds() && os.clock.setLocal(0));
    char gps[]="$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*6A";
    gps[1]='X'; assert(!Instruments::position(gps,text,sizeof text));
    gps[1]='G'; assert(Instruments::position(gps,text,sizeof text) && !strcmp(text,"GPS 48.11730, 11.51667"));
    puts("PASS: manual time, weather, validated GPS fix");
}

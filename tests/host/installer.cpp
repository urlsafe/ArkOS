#include <ArkOS.h>
#include <Updates.h>
#include <Tools.h>
#include <Preferences.h>
#include <WiFi.h>
#ifdef ARKOS_STICK
#include <M5Unified.h>
#else
#include <internal/Touch.h>
void ArkTouch::begin() {}
TouchEvent ArkTouch::poll(int16_t&,int16_t&) {return TouchEvent::None;}
#endif
#include <esp_http_client.h>
#include <mbedtls/sha256.h>
#include <fstream>
#include "Store.h"
#include "Launcher.h"
#include "Runtime.h"
#include <Boot.h>
#include <BootFixture.h>
using namespace Ark;
using std::string;
static string readFile(const string& path) {
    std::ifstream in(path,std::ios::binary);
    assert(in);
    return {std::istreambuf_iterator<char>(in),{}};
}
static void tick(unsigned dt=110) { ms+=dt; os.loop(); }
static void bootTests() {
    using namespace Board;
    const auto originalTime=ms;
    auto step=[](unsigned dt=10) { ms+=dt; return Boot::poll(desktop()); };
    auto clicks=[&](int n) {
        for (int i=0;i<n;++i) {
            button=true; assert(!step() && !step(40));
            button=false; assert(!step() && !step(40));
        }
    };
    auto ready=[&] {
        Boot::start();
        assert(!step(600) && !step() && !step() && !step(610));
    };
    auto contains=[](const char* s) { return Serial.output.find(s)!=string::npos; };
    ms=UINT32_MAX-100;
    Boot::start(); assert(!step(500)); clicks(3);
    assert(Boot::skipped() && step(1600) && !checks && !opens);
    integrity=Image::Pending;
    Boot::start(); assert(!step(600) && !step(5000) && checks==1);
    button=true; assert(!step() && !step(90) && !step(100));
    button=false; assert(!step() && !step(30));
    assert(!Boot::skipped()); clicks(2); assert(Boot::skipped() && step(1600) && opens==0);
    integrity=Image::Invalid; Boot::start(); assert(!step(600) && !step() && contains("K01"));
    assert(!step(10000)); clicks(2); assert(contains("Safe mode"));
    fault="test flash"; Boot::start(); assert(!step(600) && contains("Error code: 1")); fault=nullptr;
    integrity=Image::Unavailable; Boot::start(); assert(!step(600) && !step() && contains("K02"));
    integrity=Image::Valid;
    savedBlob="-- ArkOS/2|test|Test|Guest\ninvalid syntax +";
    ready(); assert(contains("D01") && !step(4100) && step(1550));
    // Do not run untrusted code, even at the top level, during Check or SafeMod.
    savedBlob="-- ArkOS/2|test|Test|Guest\nwhile true do end";
    opens=closed=0; ready(); clicks(2); assert(contains("Safe mode"));
    assert(!step(1000) && contains("Read-only") && opens==0 && writes==0);
    load="CPU overload"; assert(!step(1100) && contains("S01")); load=nullptr;
    assert(!step(3000) && contains("S01") && savedBlob.find("while true")!=string::npos);
    savedBlob.clear(); connected=true;
    for (int variant=0;variant<4;++variant) {
        id=variant==0?0x42:variant==3?0x60:0x58; writeOK=variant!=1; writes=0;
        ready(); assert(!step(1600) && contains("Module detected"));
        if (variant<2) {
            assert(!step(1100) && contains(variant==0?"M01":"M02"));
            assert(writes==variant && step(3500) && !strcmp(Boot::sensor(),"None"));
        } else assert(step(1100) && writes==1 && !strcmp(Boot::sensor(),variant==2?"BMP280":"BME280"));
        assert(closed==opens);
    }
    connected=false; accelerometer=true; writes=0; ready(); assert(step(1600));
    assert(!strcmp(Boot::sensor(),"ADXL345") && !writes && opens==closed);
    accelerometer=false; ready(); assert(step(1600));
    ms=originalTime;
    puts("PASS: boot gestures, stalled verification, errors, read-only SafeMod, load alert and sensor registry");
}
static void task() { assert(queuedTask); queuedTask(taskArg); tick(); }
static void send(EventType kind,int16_t x=0,int16_t y=0) { assert(Desk::dispatch({kind,x,y})); }
static bool run(const string& source) {
    Desk::Profile p{};
    if (!Desk::parse(source.data(),source.size(),p) || !Desk::startShell(source.data(),source.size())) return false;
    for (int i=0;i<5;++i) { ms+=100; if (!Desk::frame(ms)) return false; }
    return true;
}
static void appTests() {
    using E=EventType;
    auto& apps=Desk::launcher;
    auto& d=os.display;
    const auto original=savedBlob;
    assert(!apps.active());
    const auto ma=readFile("desktops/minimalaurora.adesk");
    const auto calc=readFile(".pio/host/arkstore/calculator.apa");
    shopIndex=readFile(".pio/host/arkstore/catalog.json");
    Desk::Catalog catalog{};
    assert(Desk::catalog(shopIndex.data(),shopIndex.size(),catalog,true));
    auto& item=*catalog.find("calculator");
    expectedDigest=item.sha;
    expectedBody=shopFile=calc;
    Desk::Profile profile{};
    assert(Desk::parse(calc.data(),calc.size(),profile,true));
    assert(!Desk::parse(calc.data(),calc.size(),profile) && !Desk::parse(ma.data(),ma.size(),profile,true));
    assert(!Desk::parse(calc.data(),Desk::MaxApp+1,profile,true));
    auto frame=[] { ms+=60; assert(Desk::frame(ms)); };
    auto reply=[&] { assert(queuedTask && taskArg==&Desk::store); queuedTask(taskArg); frame(); };
#ifdef ARKOS_STICK
    auto status=[&] { return d.at(8,67); };
    auto value=[&] { return d.at(5,14); };
    auto choose=[](int index) { while (index-->0) send(E::Next); send(E::Select); };
#else
    auto status=[&] { return d.at(160,133); };
    auto value=[&] { return d.at(10,29); };
    auto choose=[](int index) { send(E::Down,68,57+33*index); send(E::Tap,68,57+33*index); };
#endif
    auto install=[&] {
        frame(); send(E::Home); assert(apps.active()); // the task still owns store.buffer
        reply(); assert(lastRequest=="https://urlsafe.github.io/ArkOS/apps/catalog.json");
        choose(0); assert(!queuedTask); choose(0); assert(!queuedTask);
        choose(0); choose(1); reply(); assert(lastRequest=="https://urlsafe.github.io/ArkOS/apps/calculator.apa");
    };
    assert(run(ma));
#ifdef ARKOS_STICK
    choose(2); // Apps, Settings, ArkStore, Alerts
#else
    send(E::Tap,40,40);
#endif
    install(); assert(status()=="Installed. Open from Home." && savedApps["app0"]==calc);
    send(E::Home); assert(!apps.active() && apps.count()==1);
    for (int pass=0;pass<2;++pass) {
        if (pass) {
            Desk::stopShell(); apps.scan(); assert(run(readFile("desktops/aurora.adesk")));
        }
#ifdef ARKOS_STICK
        choose(pass?4:2);
#else
        assert((pass?d.at(79,72):d.at(79,54))=="Calculator");
        send(E::Tap,110,40);
#endif
        assert(apps.active() && value()=="0");
        int focus=0;
        auto input=[&](const string& keys,const char* result) {
            for (char c:keys) {
                int k=string("Cs%/789*456-123+0.d=").find(c);
                assert(k>=0 && k<20);
#ifdef ARKOS_STICK
                choose((k+20-focus)%20); focus=k;
#else
                send(E::Tap,40+80*(k%4),76+36*(k/4));
#endif
                if (!apps.active() || !d.labels.count({ARK_SCREEN_W==240?5:10,ARK_SCREEN_W==240?14:29})) {
                    fprintf(stderr,"Calculator stopped on %c: %s\n",c,Serial.output.c_str());
                    exit(1);
                }
            }
            if (value()!=result) fprintf(stderr,"Calculator %s: got %s, expected %s\n",keys.c_str(),value().c_str(),result);
            assert(value()==result);
        };
        input("12+34=","46"); input("*2=","92"); input("/0=","Error"); input("0.5+0.25=","0.75");
        input("C19d2s-3=","-15"); input("C25%","0.25"); input("C5/3=","1.666667");
        input("C123456+1=","123457");
        input("C999999999+1=","Error"); input("1/6=","0.166667");
        input("C0.1+0.2=","0.3"); input("C12345*6789=","83810205");
        input("C1-3=","-2"); input("*5=","-10"); input("C123456.5+0.5=","123457");
#ifdef ARKOS_STICK
        send(E::Home);
        assert(d.at(pass?15:13,pass?76:90)=="Calculator");
#else
        send(E::SwipeDown,40,10); assert(d.at(14,20)=="Notifications");
        send(E::SwipeUp,40,200); assert(value()=="123457"); send(E::Tap,290,17);
#endif
        assert(!apps.active());
    }
    shopFile.back()='!'; apps.shop(); install(); assert(status()=="Integrity check failed"); send(E::Home);
    shopFile=calc; flashFull=true; apps.shop(); install(); assert(status()=="Cannot save to flash"); send(E::Home);
    flashFull=false; assert(savedApps["app0"]==calc);
    apps.shop(); install(); assert(apps.count()==1 && status()=="Installed. Open from Home."); send(E::Home);
    queuedTask=[](void*){}; apps.shop(); frame(); assert(status()=="Not enough memory"); queuedTask=nullptr; send(E::Home);
    // Reuse all slots, including an interior gap, without touching the desktop blob.
    for (int i=0;i<6;++i) savedApps["app"+std::to_string(i)]="-- ArkApp/1|sample"+std::to_string(i)+"|Sample|Test\nfunction draw() end function event() end";
    apps.scan(); apps.shop(); install(); assert(status()=="Remove an app first"); send(E::Home);
    savedApps["app1"].clear(); apps.scan(); apps.shop(); install(); send(E::Home);
    assert(savedApps["app1"]==calc && apps.count()==6 && string(apps.name(1))=="Calculator");
    for (bool fail:{true,false}) {
        flashFull=fail; apps.menu(); choose(2); choose(1); choose(1);
        if (fail) assert(status()=="Cannot remove app");
        assert(apps.count()==(fail?6:5)); send(E::Home);
    }
    assert(savedBlob==original && savedApps["app1"].empty());
    savedApps.clear(); apps.scan();
    const string shell="-- ArkOS/2|state|State|Guest\nshared=37 function draw() ark.text(7,7,shared,1) end "
        "function event() shared=shared+1 ark.after(30) ark.launch(1) end function tick() shared=shared+1 draw() end";
    assert(run(shell));
    for (auto code:{"function event() ark.close() end", "function event() while true do end end",
                   "function event() local t={} while true do t[#t+1]={} end end"}) {
        savedApps["app0"]=string("-- ArkApp/1|state|State|Guest\nif shared or ark.open or ark.launch or ark.app then fail() end "
            "shared=99 function draw() ark.text(7,7,shared,1) end ")+code;
        apps.scan(); int n=std::stoi(d.at(7,7)); send(E::Select); frame(); assert(d.at(7,7)=="99");
        send(E::Select); if (apps.active()) { assert(status()=="Application stopped"); send(E::Home); }
        assert(d.at(7,7)==std::to_string(n+1)); frame(); assert(d.at(7,7)==std::to_string(n+2));
    }
    Desk::stopShell(); savedApps.clear(); apps.scan();
    puts("PASS: ArkStore, Calculator on both desktops, six slots, update, removal, NVS failures and VM isolation");
}
static void systemTests() {
    using namespace Desk;
    struct Alternative : Init {
        int begins=0;
        void begin(Desktop&) override { ++begins; }
        Progress poll(uint32_t) override { return Progress::Ready; }
    } custom;
    auto& host=startup(desktop());
    auto step=[&](uint32_t n=10) { ms+=n; host.tick(ms); };
    auto button=[&] { host.onEvent({EventType::Select,0,0}); };
    auto command=[&](const string& line,const string& expected="SYA:OK ") {
        Serial.input="SYA:"+line+"\n"; Serial.output.clear();
        step(); if (Serial.available()) step();
        if (Serial.output.find(expected)==string::npos) fprintf(stderr,"%s: got %s, expected %s\n",line.substr(0,30).c_str(),Serial.output.c_str(),expected.c_str());
        assert(Serial.output.find(expected)!=string::npos);
    };
    auto nextBoot=[&] {
        auto& r=static_cast<Runtime&>(host);
        r=Runtime{}; r.desk=&desktop(); r.begin();
    };
    host.begin(); assert(Serial.output.find("[boot] hi")!=string::npos);
    step(2999); assert(savedUI["setup"].empty()); step(1);
    assert(Serial.output.find("indexed")!=string::npos); step(1400); assert(savedUI["setup"].size()==2);
    nextBoot(); step(); assert(Serial.output=="[installer] menu");
    command("tree","Say hello"); command("hello","ArkOS/1"); command("tree");
    command("set desktop off","Enter manage"); command("manage");
    command("begin apa 8193","SYA:ERR"); command("begin firmware 80000","SYA:ERR");
    command("begin apa 10"); command("data aa00"); command("end "+string(64,'0'),"Incomplete");
    command("begin apa 10"); command(string(250,'a')+"SYA:set desktop off","Malformed");
    auto upload=[&](const string& kind,const string& body,bool valid=true) {
        expectedBody=body; expectedDigest=string(64,'f');
        command("begin "+kind+" "+std::to_string(body.size()));
        const char* hex="0123456789abcdef";
        for (size_t i=0;i<body.size();) {
            string packet="data ";
            for (int j=0;j<96 && i<body.size();++j) {
                uint8_t b=body[i++]; packet+=hex[b>>4]; packet+=hex[b&15];
            }
            command(packet,"SYA:OK "+std::to_string(i));
        }
        command("end "+(valid?expectedDigest:string(64,'0')),valid?"SYA:OK":"SYA:ERR");
    };
    auto calc=readFile("apps/calculator.apa");
    auto ma=readFile("desktops/minimalaurora.adesk");
    auto aurora=readFile("desktops/aurora.adesk");
    upload("apa",calc,false); assert(savedApps["app0"].empty());
    upload("apa",calc); upload("adesk",ma); upload("adesk",aurora);
    assert(savedBlob==aurora && savedDesk["prev_active"]==ma);
    savedBlob="bad"; command("check"); assert(savedBlob==ma);
    upload("apa",calc+"\n-- update"); assert(savedApps["prev_app0"]==calc);
    savedApps["app0"]="-- ArkApp/1|calculator|Calculator|Test\ninvalid +";
    command("check"); assert(savedApps["app0"]==calc);
    upload("apa","-- ArkApp/1|calculator|Calc|Test\nfunction draw() end function event() broken() end");
    launcher.launch(0); launcher.event({EventType::Select,0,0});
    assert(savedApps["app0"]==calc); launcher.event({EventType::Home,0,0});
    upload("adesk",aurora); command("rollback @desktop"); assert(savedBlob==ma);
    assert(store.selected()); savedBlob.clear(); assert(!desktop().check()); savedBlob=ma;
    flashFull=true;
    assert(!ZsaSH::save("active",aurora.data(),aurora.size()) && savedBlob==ma);
    flashFull=false;
    command("begin apa 12"); command("data 00"); step(9001);
    command("data 11","SYA:ERR"); assert(savedApps["app0"]==calc);
    command("route weather calculator"); command("set bluetooth off"); command("set desktop off");
    assert(redirect(Feature::Weather) && launcher.active()); launcher.event({EventType::Home,0,0});
    command("set init custom","SYA:ERR"); command("set guard custom","SYA:ERR");
    nextBoot(); step(); assert(Serial.output.find("No Desk")!=string::npos);
    assert(!os.bluetooth.start()); button(); step(12001); assert(os.brightness()>0);
    command("hello"); step(2990); assert(os.brightness()>0); step(10); assert(os.brightness()==0);
    command("tree"); command("set desktop on"); step(10001); assert(os.brightness()>0);
    command("hello"); step(3100); command("remove calculator"); assert(savedApps["app0"].empty());
    command("set guard off"); nextBoot(); step(); assert(!ZsaSH::restore("active"));
    savedUI["guard"]="bad"; nextBoot(); assert(Serial.output.find("security system")!=string::npos);
    button(); step(); assert(Serial.output=="[installer] menu");
    savedUI["guard"].clear(); savedUI["init"]="broken"; nextBoot(); assert(Serial.output.find("faulty")!=string::npos);
    button(); step(); savedUI["init"].clear(); savedUI["services"]="broken";
    static_cast<Runtime&>(host).custom=&custom; host.begin(); step(); assert(custom.begins==1);
    assert(savedUI["services"]!="broken");
    puts("PASS: RunRun timing, custom Init, SYA! uploads, rollback, headless reconnect, guard bypass and settings recovery");
}
int main(int argc,char** argv) {
    const bool waveTest=argc==2 && string(argv[1])=="--wave";
    if (waveTest) {
        struct Idle : Desktop {
            const char* name() const override { return "test"; }
            void begin() override {}
            void onEvent(const Event&) override {}
        };
        static Idle idle;
        os.begin(idle);
    }
    if (argc==2 && string(argv[1])=="--system") { systemTests(); return 0; }
    if (argc>1 && !waveTest) {
        for (int i=1;i<argc;++i) {
            const string path=argv[i], data=readFile(path);
            bool ok=false;
            if (path.size()>=4 && path.substr(path.size()-4)==".apa") {
                Desk::Profile profile{};
                if (Desk::parse(data.data(),data.size(),profile,true)) {
                    ok=Desk::startApplication(data.data(),data.size());
                    for (int step=0;ok && step<5 && !Desk::appClosed();++step) {
                        ms+=100;
                        ok=Desk::appFrame(ms);
                    }
                    Desk::endApplication();
                }
            } else ok=run(data);
            if (!ok) { fprintf(stderr,"Failed: %s\n",argv[i]); return 1; }
            printf("%s: %dx%d startup passed\n",argv[i],ARK_SCREEN_W,ARK_SCREEN_H);
            Desk::stopShell();
        }
        return 0;
    }
    shopIndex=readFile(".pio/host/shop/catalog.json");
    string offer="app 13 0.5.0-dev 1536000 "+string(64,'a')+"\n";
    assert(Desk::Updates::parse(offer.c_str(),"app"));
    assert(!Desk::Updates::parse(("app -1 0.5.0 1500000 "+string(64,'a')).c_str(),"app"));
    assert(!Desk::Updates::parse(("app 2 0.5.0 9900000 "+string(64,'a')).c_str(),"app"));
    assert(!Desk::Updates::parse(offer.c_str(),"other") && !Desk::Updates::parse((offer+"tail").c_str(),"app"));
    Desk::Tools::open(); Desk::Tools::draw();
    for (int i=0;i<7;++i) {
        for(int j=0;j<i;++j) assert(Desk::Tools::event({EventType::Next,0,0}));
        assert(Desk::Tools::event({EventType::Select,0,0}));
        assert(Desk::Tools::event({EventType::Home,0,0}));
    }
    assert(!Desk::Tools::event({EventType::Home,0,0}));
    if (!waveTest) bootTests();
    Desk::Catalog list{};
    assert(Desk::catalog(shopIndex.data(),shopIndex.size(),list));
    auto& d=os.display;
    for (unsigned i=0; i<list.count; ++i) {
        const auto& item=list.items[i];
        if (waveTest && strcmp(item.id,"easywave")) continue;
        auto file=readFile("desktops/"+string(item.id)+".adesk");
        Desk::Profile p{};
        assert(Desk::parse(file.data(),file.size(),p));
        assert(Desk::matches(item,p,file.size(),item.sha));
        assert(!Desk::matches(item,p,file.size(),"invalid"));
        assert(!Desk::matches(item,p,file.size()-1,item.sha));
        assert(setRussian(true) && run(file));
        send(EventType::Minute); send(EventType::WeatherChanged);
        assert(setRussian(false) && Desk::redraw());
        if (waveTest) {
            using E=EventType;
            Desk::active=p;
            send(E::SwipeUp,100,100); send(E::SwipeUp,100,100); send(E::Select);
            assert(!Desk::onDesktop());
            send(E::Select); send(E::Select); tick(); send(E::WifiChanged);
            assert(os.wifi.count()>0);
            send(E::Select);
#ifdef ARKOS_STICK
            send(E::Select); send(E::Select);
            send(E::Previous); send(E::Select); send(E::Previous); send(E::Select);
#else
            auto tap=[](int x,int y){ send(E::Down,x,y); send(E::Tap,x,y); };
            tap(25,85); tap(280,215);
#endif
            assert(WiFi.network=="Ark Lab" && WiFi.password=="1");
            os.wifi.disconnect(); send(E::Home); send(E::Home);
            assert(Desk::onDesktop()); Desk::active={}; Desk::stopShell();
            puts("PASS: EasyWave carousel, settings, scan, password keyboard and return"); return 0;
        }
        Desk::stopShell();
        assert(run(file));
        send(EventType::Minute); send(EventType::WeatherChanged);
#ifdef ARKOS_STICK
        send(EventType::Next); send(EventType::Previous);
#else
        send(EventType::SwipeLeft); send(EventType::SwipeRight);
#endif
        Desk::stopShell();
    }
    assert(!waveTest);
    // A completely new desktop can run stateful code and timers without firmware changes.
    const string head="-- ArkOS/2|bench|Bench|Guest\n";
    assert(setRussian(true));
    assert(run(head+"function draw() ark.text(1,1,ark.info('language')..ark.language(),0xffffff) end function event() end"));
    assert(d.at(1,1)=="ruru"); assert(setRussian(false) && Desk::redraw()); assert(d.at(1,1)=="enen");
    Desk::stopShell();
    const string counter=head+"local n=0 function draw() ark.text(1,1,n,0xffffff) end "
        "function event(k) n=n+7 draw() ark.after(20) end function tick() n=n*2 draw() end";
    assert(run(counter)); assert(d.at(1,1)=="0");
    send(EventType::Select); assert(d.at(1,1)=="7");
    assert(Desk::frame(ms+21) && d.at(1,1)=="14");
    Desk::stopShell();
    assert(!run("{\"format\":\"arkos/1\"}"));
    assert(!run("-- ArkOS/2|../file|Name|Guest\nreturn"));
    assert(!run(counter+string(1,'\0')) && !run(counter+string(16384,' ')));
    Desk::Store store;
    savedBlob="bad"; assert(!store.load());
    for (const auto* code:{"invalid syntax +", "function draw() end", "while true do end", "local t={} while true do t[#t+1]={} end",
            "function event() end function draw() ark.rect(-1,0,30,30,0) end", "function event() end function draw() for i=1,10 do ark.clear(0) end end",
            "os.execute('false')", "require('io')", "debug.sethook()", "load('return 1')"}) {
        string bad=head+code;
        assert(!store.install(bad.data(),bad.size()) && savedBlob=="bad");
    }
    assert(run(head+"function draw() end function event() while true do end end"));
    assert(!Desk::dispatch({EventType::Select,0,0}));
    assert(Desk::warning() && strstr(Desk::warning(),"Instruction"));
    assert(!run(head+"for i=1,200 do io.open('test','w') end") && strstr(Desk::warning(),"File API"));
    assert(!run(head+"function draw() broken() end function event() end") && !Desk::warning());
    assert(run(head+"-- io.open in comments\nfunction draw() end function event() end") && !Desk::warning());
    Desk::stopShell();
    savedBlob.clear();
#ifdef ARKOS_STICK
    auto A=[] { M5.BtnA.click=true; tick(); };
    auto B=[] { M5.BtnB.click=true; tick(); };
    auto back=[] { M5.BtnA.hold=true; tick(); };
    os.begin(Desk::startup(desktop())); tick(3000); tick(1500);
    assert(d.at(10,7)=="ArkOS-Installer");
    A(); tick(); assert(savedBlob==readFile("desktops/easywave.adesk")); back();
    B(); B(); B(); A(); tick(); assert(d.at()=="Choose Wi-Fi"); A(); assert(d.at()=="Key"); back(); back(); back();
    B(); A(); assert(d.at()=="MinimalAurora");
    auto previous=savedBlob;
    assert(previous==readFile("desktops/minimalaurora.adesk"));
    B(); A(); assert(d.at()=="Settings"); back(); assert(d.at()=="MinimalAurora"); back();
    Serial.input="ARK:BEGIN\nARK:DATA:gg\n"; tick(); assert(Serial.output=="ARK:ERROR");
    Serial.input="ARK:BEGIN\n"; tick(); tick(10001); assert(savedBlob==previous);
    assert(os.wifi.connect("example")); WiFi.link=WL_CONNECTED; tick(); task();
    const auto file=readFile("desktops/aurora.adesk");
    shopFile=expectedBody=file;
    expectedDigest=list.find("aurora")->sha;
    B(); B(); A(); task(); assert(lastRequest.find("supabase.co")!=string::npos); A();
    task(); for (int i=0;i<4;++i) tick();
    assert(d.at(36,10)=="Aurora" && savedBlob==file); back();
    storageOffline=true;
    B(); B(); A(); task(); assert(lastRequest.find("github.io")!=string::npos);
    assert(d.at(10,7)=="Desktop shop");
    for (unsigned i=0; i<list.count; i+=3) {
        assert(d.at(14,27)==list.items[i].name);
        for (unsigned j=0;j<3 && j+i<list.count;++j) B();
        A();
    }
    assert(d.at(14,27)=="Aurora");
    shopFile[0]='!'; A(); task(); assert(savedBlob==file); storageOffline=false;
    httpStatus=500; B(); B(); A(); task(); assert(savedBlob==file && d.at(10,118)=="Download failed. Retry.");
    httpStatus=200; shopIndex=string(4097,'a'); B(); B(); A(); task(); assert(savedBlob==file);
    shopIndex="[]"; B(); B(); A(); task(); assert(savedBlob==file && d.at(10,118)=="Invalid catalog");
    flashFull=true; B(); A(); assert(savedBlob==file && d.at(10,118)=="Cannot save to flash");
    flashFull=false; assert(store.load() && string(Desk::active.id)=="aurora");
    puts("PASS: Installer, Wi-Fi, HTTPS, mirror, pagination, USB and NVS failures");
#else
    assert(run(readFile("desktops/ember.adesk")));
    // Uptime is reported in whole seconds. A 2100 ms jump may cross three boundaries.
    send(EventType::Tap,38,65); ms+=2000; assert(Desk::frame(ms) && d.at(19,64)=="2 s");
    send(EventType::SwipeRight); assert(d.at(19,64)=="0 s");
    send(EventType::Tap,290,222); assert(!Desk::atHome()); send(EventType::Home); assert(Desk::atHome());
    Desk::stopShell(); os.begin(desktop());
    assert(os.wifi.connect("example")); WiFi.link=WL_CONNECTED; tick(); task();
#endif
    Desk::stopShell();
    appTests();
    printf("PASS: %dx%d Lua shells, custom events, timers, runtime limits and recovery\n",ARK_SCREEN_W,ARK_SCREEN_H);
}

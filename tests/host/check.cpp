#include <ArkOS.h>
#include <internal/Touch.h>
#include <BluetoothSerial.h>
#include <WiFi.h>
#include <ping/ping_sock.h>
using namespace Ark;
void ArkTouch::begin() {}
TouchEvent ArkTouch::poll(int16_t&, int16_t&) {return TouchEvent::None;}
struct Observer : Module {
    int events=0;
    void onEvent(const Event&) override { ++events; }
} mods[9];
struct Desk : Desktop {
    int events=0, pings=0, homes=0, bt=0;
    const char* name() const override {return "test";}
    void begin() override {}
    void onEvent(const Event& e) override {
        ++events;
        assert(mods[0].events==events && mods[7].events==events);
        pings += e.type==EventType::PingFinished;
        homes += e.type==EventType::Home;
        bt += e.type==EventType::BluetoothChanged;
    }
} desk;
void tick(unsigned dt=100) { ms+=dt; os.loop(); }
int main() {
    for(int i=0;i<8;i++) {assert(os.attach(mods[i])); assert(!os.attach(mods[i]));}
    assert(!os.attach(mods[8])); os.begin(desk); assert(!os.attach(mods[8]));
    home=true; tick(); tick(); assert(desk.homes==1); home=false; tick();
    auto& w=os.wifi;
    assert(w.state()==WifiState::Off && !w.connect("") && !w.ping(WiFi.gatewayIP()));
    assert(!w.connect(String(33,'x').c_str()) && !w.connect("demo", String(65,'x').c_str()));
    assert(w.scan()); tick();
    assert(w.count()==2 && String(w.network(0))=="Ark Lab" && String(w.network(1))=="Guest");
    assert(!w.network(-1) && !w.network(2));
    for (int i=0;i<20;++i) WiFi.networks.push_back(std::to_string(i));
    WiFi.scanResult=WiFi.networks.size(); assert(w.scan()); tick(); assert(w.count()==16);
    WiFi.scanResult=WIFI_SCAN_RUNNING; ms=UINT32_MAX-500; assert(w.scan()); tick(14999);
    assert(w.state()==WifiState::Scanning && !w.connect("demo")); tick(1);
    assert(w.state()==WifiState::ScanFailed && WiFi.radio==WIFI_OFF);
    os.configure(1<<int(Feature::Wifi)); assert(!w.scan() && !w.connect("demo")); os.configure(0);
    assert(w.connect("demo")); tick();
    assert(!WiFi.saved && !WiFi.automatic && w.state()==WifiState::Connecting);
    WiFi.link=WL_CONNECTED; tick(); assert(w.connected() && w.ssid()=="demo" && w.rssi()==-48);
    assert(!w.connect("other") && !w.ping(WiFi.broadcastIP()) && !w.ping(w.gateway(), 0));
    assert(w.ping(w.gateway()) && !w.ping(w.gateway())); tick(); assert(desk.pings==0);
    cb.on_ping_end(&cb,nullptr); assert(desk.pings==0); tick(); tick();
    assert(w.pingState()==PingState::Reply && w.pingMs()==15 && desk.pings==1);
    result[1]=0; assert(w.ping(w.gateway())); cb.on_ping_end(&cb,nullptr); tick();
    assert(w.pingState()==PingState::Timeout && w.pingMs()==0 && desk.pings==2);
    assert(w.ping(w.gateway())); assert(w.disconnect()); tick(); cb.on_ping_end(&cb,nullptr); tick();
    assert(w.pingState()==PingState::Cancelled && desk.pings==3 && !sessions);
    assert(w.connect("demo")); WiFi.link=WL_NO_SSID_AVAIL; tick(); assert(w.state()==WifiState::Failed);
    ms=UINT32_MAX-50; assert(w.connect("demo",nullptr,200)); tick(); tick();
    assert(w.state()==WifiState::TimedOut && WiFi.radio==WIFI_OFF);
    assert(w.connect("demo")); WiFi.link=WL_CONNECTED; tick(); WiFi.link=WL_IDLE_STATUS; tick();
    assert(w.state()==WifiState::Disconnected && WiFi.radio==WIFI_OFF);
    auto& b=os.bluetooth; uint8_t message=42;
    assert(!b.enabled() && !b.connected() && b.read()==-1 && !b.available() && !b.start(""));
    startOk=false; assert(!b.start() && !b.enabled()); startOk=true;
    assert(b.start() && !b.start() && b.enabled() && !b.write(&message,1)); tick();
    client=true; tick(); assert(b.connected() && b.available() && b.read()==42 && b.write(&message,1)==1);
    assert(b.disconnect()); tick(); b.stop(); tick(); assert(!b.enabled() && desk.bt==4);
    puts("PASS: modules, BOOT, Wi-Fi, timeout across millis wrap, ping completion/timeout/cancel, SPP (fake drivers)");
}

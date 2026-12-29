#include "Updates.h"
#include <Firmware.h>
#include <Target.h>
#include <atomic>
#ifdef ARDUINO_ARCH_ESP32
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#endif

namespace Desk { namespace Updates {
using namespace Ark;
namespace {
std::atomic<State> phase{State::Idle};
std::atomic<unsigned> progress{0};
bool enabled=false, notified=false;
char target[80]{}, revision[38]{}, hash[65]{};
unsigned length=0, build=0;
#ifdef ARDUINO_ARCH_ESP32
struct Response { char body[256]{}; unsigned n=0; bool image=false, failed=false; };
esp_err_t receive(esp_http_client_event_t* event) {
    if (event->event_id!=HTTP_EVENT_ON_DATA) return ESP_OK;
    auto& r=*static_cast<Response*>(event->user_data);
    unsigned len=event->data_len;
    if (r.failed || esp_http_client_get_status_code(event->client)!=200 || len>(r.image?length:sizeof r.body-1)-r.n) {
        r.failed=true; return ESP_FAIL;
    }
    if (r.image) {
        if (!Firmware::append((uint8_t*)event->data,len)) { r.failed=true; return ESP_FAIL; }
        progress.store((r.n+len)*100/length);
    } else memcpy(r.body+r.n,event->data,len);
    r.n+=len;
    return ESP_OK;
}
void worker(void*) {
    Response r;
    r.image=phase.load()==State::Writing;
    char url[196];
    if (r.image) snprintf(url,sizeof url,"https://urlsafe.github.io/ArkOS/updates/%s.bin?v=%u",target,build);
    else snprintf(url,sizeof url,"https://urlsafe.github.io/ArkOS/updates/%s.txt",target);
    esp_http_client_config_t cfg{};
    cfg.url=url; cfg.user_agent="ArkOS/" ARKOS_VERSION; cfg.crt_bundle_attach=esp_crt_bundle_attach;
    cfg.timeout_ms=12000; cfg.disable_auto_redirect=true; cfg.user_data=&r; cfg.event_handler=receive;
    auto client=esp_http_client_init(&cfg);
    bool ok=client && (!r.image || Firmware::begin(length)) && esp_http_client_perform(client)==ESP_OK &&
            esp_http_client_get_status_code(client)==200 && !r.failed && esp_http_client_is_complete_data_received(client);
    if (client) esp_http_client_cleanup(client);
    if (r.image) {
        ok=ok && r.n==length && Firmware::finish(hash);
        if (!ok) Firmware::cancel();
        phase.store(ok?State::Complete:State::Failed);
    } else {
        ok=ok && r.n==strlen(r.body) && parse(r.body,target);
        phase.store(!ok?State::Failed:build>ARKOS_BUILD?State::Offered:State::Current);
    }
    vTaskDelete(nullptr);
}
#endif
void start(State s) {
    phase.store(s);
#ifdef ARDUINO_ARCH_ESP32
    if (xTaskCreate(worker,"ark-update",14336,nullptr,1,nullptr)==pdPASS) return;
#endif
    phase.store(State::Failed);
}
bool ready() {
#ifdef ARKOS_CUSTOM_BOARD
    return false; // Custom pin maps are local builds with no public update feed.
#else
    return enabled && Firmware::dual() && !Firmware::pending() && os.wifi.connected() && os.clock.synced();
#endif
}
}
bool parse(const char* text,const char* profile) {
    char id[80]{}, ver[24]{}, sha[65]{}, tail, number[10]{}, size[9]{};
    if (!text || !profile || sscanf(text,"%79s %9s %23s %8s %64s %c",id,number,ver,size,sha,&tail)!=5 || strcmp(id,profile) ||
        strspn(number,"0123456789")!=strlen(number) || strspn(size,"0123456789")!=strlen(size) ||
        strspn(sha,"0123456789abcdef")!=64 || strspn(ver,"0123456789abcdefghijklmnopqrstuvwxyz.-")!=strlen(ver)) return false;
    unsigned num=strtoul(number,nullptr,10), bytes=strtoul(size,nullptr,10);
    if (!num || bytes<1000000 || bytes>0x640000) return false;
    build=num; length=bytes; strcpy(hash,sha);
    snprintf(revision,sizeof revision,"%s #%u",ver,build); return true;
}
State state() { return phase.load(); }
unsigned percent() { return progress.load(); }
const char* version() { return revision; }
void poll(const char* name,bool protectedBoot) {
    enabled=protectedBoot;
    if (state()==State::Complete) {
#ifdef ARDUINO_ARCH_ESP32
        ESP.restart();
#endif
        return;
    }
    if (!target[0]) snprintf(target,sizeof target,"ArkOS-%s-" ARKOS_BOARD "-app",!strncmp(name,"ArkOS-",6)?name+6:name);
    if (state()==State::Idle && ready() && os.weather.state()!=WeatherState::Loading) check();
}
void check() {
    if (!ready() || state()==State::Writing || state()==State::Checking || state()==State::Complete) return;
    notified=false; start(State::Checking);
}
void accept() {
    if (state()==State::Offered && ready()) { progress.store(0); start(State::Writing); }
}
void dismiss() { notified=true; }
bool prompt() { return state()==State::Offered && ready() && !notified; }
} }

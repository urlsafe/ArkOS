#include "ArkOS.h"
#include "internal/SavedNetworks.h"
#include <WiFi.h>
#include <atomic>
#include <lwip/ip_addr.h>
#include <ping/ping_sock.h>

namespace {
// Only the IDF ping task writes the completion. No driver callback may call UI code.
constexpr int32_t Pending = -3, Error = -2, NoReply = -1;
std::atomic<int32_t> completion{Pending};

bool offlineStudio() {
#if defined(ARDUINO_ARCH_ESP32) && defined(CONFIG_IDF_TARGET_ESP32) && !defined(ARKOS_STICK)
    // The offline CYD Studio model has no PHY. Its virtual eFuse holds the
    // locally administered address 02:41:52:4b:4f:53, distinct from factory MACs.
    return ESP.getEfuseMac()==0x534f4b524102ULL;
#else
    return false;
#endif
}

void pingEnded(esp_ping_handle_t session, void*) {
    uint32_t sent = 0, replies = 0, elapsed = 0;
    esp_ping_get_profile(session, ESP_PING_PROF_REQUEST, &sent, sizeof sent);
    esp_ping_get_profile(session, ESP_PING_PROF_REPLY, &replies, sizeof replies);
    esp_ping_get_profile(session, ESP_PING_PROF_TIMEGAP, &elapsed, sizeof elapsed);
    esp_ping_delete_session(session);
    completion.store(replies ? static_cast<int32_t>(elapsed) : (sent ? NoReply : Error));
}
}  // namespace

namespace Ark {

bool Wifi::scan() {
    if (!os.enabled(Feature::Wifi) || connected() || _state==WifiState::Connecting) return false;
    if (_state==WifiState::Scanning) return true;
    _count=0;
    if (offlineStudio()) {
        strcpy(_names[_count++],"CYD Studio (offline)");
        _state=WifiState::Scanned; return true;
    }
    WiFi.persistent(false);
    WiFi.setAutoReconnect(false);
    if (!WiFi.mode(WIFI_STA) || WiFi.scanNetworks(true)==WIFI_SCAN_FAILED) {
        WiFi.mode(WIFI_OFF); _state=WifiState::ScanFailed; return false;
    }
    _started=millis(); _state=WifiState::Scanning;
    return true;
}

bool Wifi::connect(const char* ssid, const char* password, uint32_t timeoutMs) {
    if (!os.enabled(Feature::Wifi) || _state==WifiState::Scanning) return false;
    if (offlineStudio()) { _state=WifiState::Failed; return false; }
    if (!ssid || !*ssid || strlen(ssid) > 32 || (password && strlen(password) > 64) ||
        !timeoutMs || _state == WifiState::Connecting || connected()) return false;

    WiFi.persistent(false);  // prohibit the Wi-Fi driver from persisting plaintext
    WiFi.setAutoReconnect(false);
    if (!WiFi.mode(WIFI_STA) || WiFi.begin(ssid, password) == WL_CONNECT_FAILED) {
        WiFi.mode(WIFI_OFF);
        _state = WifiState::Failed;
        return false;
    }
    strcpy(_pending,ssid); strcpy(_secret,password?password:"");
    _saved=false;
    _started = _lastPoll = millis();
    _timeout = timeoutMs;
    if (_ping != PingState::Pending) {
        _ping = PingState::Idle;
        _pingMs = 0;
    }
    _state = WifiState::Connecting;
    return true;
}

void Wifi::poll(uint32_t nowMs) {
    if (_state==WifiState::Scanning) {
        int found=WiFi.scanComplete();
        if (found==WIFI_SCAN_RUNNING && nowMs-_started<15000) return;
        // The ESP driver returns strongest signals first. Keep the original SSID bytes.
        for (int i=0;i<found && _count<16;++i) {
            String name=WiFi.SSID(i);
            if (!name.length() || name.length()>32 || strlen(name.c_str())!=name.length()) continue;
            int j=0;
            while (j<_count && name!=_names[j]) ++j;
            if (j==_count) strcpy(_names[_count++],name.c_str());
        }
        WiFi.scanDelete(); WiFi.mode(WIFI_OFF);
        _state=found<0 ? WifiState::ScanFailed : WifiState::Scanned;
        return;
    }
    if (_state != WifiState::Connecting && !connected()) return;
    if (nowMs - _lastPoll < 100) return;
    _lastPoll = nowMs;
    const wl_status_t status = WiFi.status();
    if (status == WL_CONNECTED) {
        if (!connected()) {
            _saved=SavedNetworks::save(_pending,_secret);
            memset(_secret,0,sizeof _secret);
        }
        _state = WifiState::Connected;
    } else if (connected()) {
        disconnect();
        _state = WifiState::Disconnected;
    } else if (status == WL_CONNECT_FAILED || status == WL_NO_SSID_AVAIL) {
        disconnect();
        _state = WifiState::Failed;
    } else if (nowMs - _started >= _timeout) {
        disconnect();
        _state = WifiState::TimedOut;
    }
}

bool Wifi::disconnect() {
    memset(_secret,0,sizeof _secret);
    if (_state==WifiState::Scanning) WiFi.scanDelete();
    if (_ping == PingState::Pending) _cancelPing = true;
    if (WiFi.getMode() != WIFI_OFF) WiFi.disconnect();
    const bool stopped = WiFi.mode(WIFI_OFF);
    _state = stopped ? WifiState::Off : WifiState::Failed;
    return stopped;
}

bool Wifi::reconnect(unsigned slot) {
    char ssid[33]{}, pass[65]{};
    bool ok=os.enabled(Feature::Wifi) && SavedNetworks::load(slot,ssid,pass) && connect(ssid,pass);
    for (volatile char* p=pass;p<pass+sizeof pass;++p) *p=0;
    return ok;
}
bool Wifi::forget() {
    if (_state==WifiState::Connecting || connected()) disconnect();
    if (!SavedNetworks::clear()) return false;
    _saved=false; return true;
}

IPAddress Wifi::ip() const { return connected() ? WiFi.localIP() : IPAddress(); }
IPAddress Wifi::gateway() const { return connected() ? WiFi.gatewayIP() : IPAddress(); }
String Wifi::ssid() const { return connected() ? WiFi.SSID() : String(); }
int32_t Wifi::rssi() const { return connected() ? WiFi.RSSI() : 0; }

bool Wifi::ping(IPAddress target, uint32_t timeoutMs) {
    if (!connected() || _ping == PingState::Pending || !timeoutMs || timeoutMs > 10000 ||
        target[0] == 0 || target[0] >= 224 || target == WiFi.broadcastIP()) return false;

    esp_ping_config_t config = ESP_PING_DEFAULT_CONFIG();
    config.count = 1;
    config.interval_ms = 0;
    config.timeout_ms = timeoutMs;
    IP_ADDR4(&config.target_addr, target[0], target[1], target[2], target[3]);
    esp_ping_callbacks_t callbacks{};
    callbacks.on_ping_end = pingEnded;
    esp_ping_handle_t session = nullptr;
    completion.store(Pending);
    _cancelPing = false;
    _pingMs = 0;
    if (esp_ping_new_session(&config, &callbacks, &session) != ESP_OK ||
        esp_ping_start(session) != ESP_OK) {
        if (session) esp_ping_delete_session(session);
        _ping = PingState::Error;
        return false;
    }
    _ping = PingState::Pending;
    return true;
}

bool Wifi::finishPing() {
    if (_ping != PingState::Pending) return false;
    const int32_t result = completion.load();
    if (result == Pending) return false;
    if (_cancelPing) _ping = PingState::Cancelled;
    else if (result == Error) _ping = PingState::Error;
    else if (result == NoReply) _ping = PingState::Timeout;
    else {
        _pingMs = result;
        _ping = PingState::Reply;
    }
    return true;
}

}  // namespace Ark

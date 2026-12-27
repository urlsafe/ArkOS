#pragma once
#include <IPAddress.h>
enum wl_status_t { WL_IDLE_STATUS, WL_CONNECTED, WL_NO_SSID_AVAIL, WL_CONNECT_FAILED };
enum { WIFI_OFF, WIFI_STA };
struct FakeWiFi {
    bool saved=true, automatic=true;
    int radio=WIFI_OFF;
    std::string network, password;
    wl_status_t link=WL_IDLE_STATUS;
    void persistent(bool b) { saved=b; }
    void setAutoReconnect(bool b) { automatic=b; }
    bool mode(int m) { radio=m; return true; }
    wl_status_t begin(const char* name, const char* key) {
        network = name; password = key ? key : "";
        return link;
    }
    void disconnect() { link=WL_IDLE_STATUS; }
    int getMode() { return radio; }
    wl_status_t status() { return link; }
    IPAddress localIP() { return {192,168,1,2}; }
    IPAddress gatewayIP() { return {192,168,1,1}; }
    IPAddress broadcastIP() { return {192,168,1,255}; }
    String SSID() {return "demo";}
    int RSSI() { return -48; }
};
inline FakeWiFi WiFi;

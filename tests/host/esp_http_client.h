#pragma once
#include <cassert>
#include <string>
#include <esp_err.h>
constexpr int HTTP_EVENT_ON_DATA=1;
struct esp_http_client_event_t {int event_id; void* user_data; const char* data; int data_len;};
struct esp_http_client_config_t {
    const char *url, *user_agent;
    int (*crt_bundle_attach)(void*);
    bool disable_auto_redirect;
    int timeout_ms;
    int (*event_handler)(esp_http_client_event_t*);
    void* user_data;
};
inline std::string geo = R"({"latitude":"52.52","longitude":"13.41"})";
inline int httpStatus=200, transport=ESP_OK;
inline std::string shopIndex, shopFile, lastRequest;
inline bool storageOffline=false;
inline std::string weather = R"({"utc_offset_seconds":19800,"current":{"temperature_2m":-1.5,"weather_code":71}})";
inline auto esp_http_client_init(esp_http_client_config_t* cfg) {return cfg;}
inline int esp_http_client_perform(esp_http_client_config_t* cfg) {
    assert(cfg->crt_bundle_attach && cfg->disable_auto_redirect && cfg->timeout_ms);
    assert(!strncmp(cfg->url,"https://",8));
    if (transport!=ESP_OK) return transport;
    lastRequest = cfg->url;
    bool storage = strstr(cfg->url,".supabase.co/storage/v1/object/public/arkos-desktops/v3/");
    if (storage && storageOffline) return ESP_FAIL;
    bool shop = storage || strstr(cfg->url,"urlsafe.github.io/ArkOS/desktops/v3/") || strstr(cfg->url,"urlsafe.github.io/ArkOS/apps/");
    bool lookup = strstr(cfg->url,"get.geojs.io");
    if (!lookup && !shop) assert(strstr(cfg->url,"api.open-meteo.com") && strstr(cfg->url,"timezone=auto"));
    const auto& body = shop ? (strstr(cfg->url,"catalog.json") ? shopIndex : shopFile) : lookup ? geo : weather;
    for (size_t i=0; i<body.size(); i+=37) {
        esp_http_client_event_t e{HTTP_EVENT_ON_DATA,cfg->user_data,body.data()+i,int(std::min(body.size()-i,size_t(37)))};
        if (cfg->event_handler(&e)!=ESP_OK) return ESP_FAIL;
    }
    return ESP_OK;
}
inline int esp_http_client_get_status_code(void*) {return httpStatus;}
inline void esp_http_client_cleanup(void*) {}

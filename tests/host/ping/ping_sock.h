#pragma once
#include <cassert>
using esp_ping_handle_t = void*;
constexpr int ESP_OK=0;
enum {ESP_PING_PROF_REQUEST, ESP_PING_PROF_REPLY, ESP_PING_PROF_TIMEGAP};
struct esp_ping_config_t { uint32_t count, interval_ms, timeout_ms; IPAddress target_addr; };
#define ESP_PING_DEFAULT_CONFIG() {}
struct esp_ping_callbacks_t { void (*on_ping_end)(esp_ping_handle_t, void*); };
inline esp_ping_callbacks_t cb;
inline uint32_t result[3] = {1,1,15};
inline int sessions = 0;
inline int esp_ping_new_session(esp_ping_config_t* c, esp_ping_callbacks_t* f, void** h) {
    assert(!sessions++ && c->count==1 && c->target_addr[0]==192 && c->timeout_ms==1000);
    cb=*f; *h=&cb; return ESP_OK;
}
inline int esp_ping_start(void*) {return ESP_OK;}
inline void esp_ping_delete_session(void*) { --sessions; }
inline void esp_ping_get_profile(void*,int key,uint32_t* v,size_t) { *v=result[key]; }

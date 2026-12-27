#include <ArkOS.h>
#include <Preferences.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <mbedtls/sha256.h>
#include "Store.h"

namespace Desk {
namespace {
// Public, read-only object URLs. No API key or database credentials on devices.
const char* const origins[]={
    "https://givdayvbxjlhbtkowucf.supabase.co/storage/v1/object/public/arkos-desktops/v2/",
    "https://urlsafe.github.io/ArkOS/desktops/"
};

esp_err_t receive(esp_http_client_event_t* e) {
    if (e->event_id!=HTTP_EVENT_ON_DATA) return ESP_OK;
    auto& s=*static_cast<Store*>(e->user_data);
    if (s.error || size_t(e->data_len)>s.limit-s.size) {
        s.error="Response too large";
        return ESP_FAIL;
    }
    memcpy(s.buffer+s.size,e->data,e->data_len);
    s.size+=e->data_len;
    return ESP_OK;
}

void download(void* arg) {
    auto& s=*static_cast<Store*>(arg);
    for (const char* base:origins) {
        char url[180];
        if (s.item) snprintf(url,sizeof url,"%s%s.adesk",base,s.item->id);
        else snprintf(url,sizeof url,"%scatalog.json",base);
        s.error=nullptr;
        s.size=0;
        s.limit=s.item?s.item->bytes:MaxIndex;
        esp_http_client_config_t cfg{};
        cfg.url=url;
        cfg.crt_bundle_attach=esp_crt_bundle_attach;
        cfg.timeout_ms=9000;
        cfg.user_agent="ArkOS/" ARKOS_VERSION;
        cfg.disable_auto_redirect=true;
        cfg.event_handler=receive;
        cfg.user_data=&s;
        auto client=esp_http_client_init(&cfg);
        if (!client) { s.error="Not enough memory"; break; }
        const bool ok=esp_http_client_perform(client)==ESP_OK &&
            esp_http_client_get_status_code(client)==200 && !s.error && s.size;
        esp_http_client_cleanup(client);
        if (!ok) { s.error="Download failed. Retry."; continue; }
        s.buffer[s.size]=0;
        if (!s.item && !catalog(s.buffer,s.size,s.list)) s.error="Invalid catalog";
        break;
    }
    s.done.store(true);
    vTaskDelete(nullptr);
}
} // namespace

bool Store::start(const Item* selected) {
    done.store(false);
    item=selected;
    return xTaskCreate(download,"adesk",12288,this,1,nullptr)==pdPASS;
}

bool Store::load() {
    size=0;
    Preferences nv;
    if (!nv.begin("arkdesk",true,"desks")) return false;
    size=nv.getBytesLength("active");
    const bool ok=size && size<=MaxFile && nv.getBytes("active",buffer,size)==size;
    nv.end();
    return ok && parse(buffer,size,active);
}

bool Store::install(const char* data, size_t count, const char* usbHash) {
    shellError=false;
    Profile next{};
    error="Invalid .adesk";
    if (!parse(data,count,next)) return false;
    if (item || usbHash) {
        error="Integrity check failed";
        uint8_t digest[32]; char hash[65];
        if (mbedtls_sha256_ret(reinterpret_cast<const uint8_t*>(data),count,digest,0)) return false;
        for (int i=0;i<32;++i) snprintf(hash+2*i,3,"%02x",digest[i]);
        if (usbHash ? strcmp(hash,usbHash)!=0 : !matches(*item,next,count,hash)) return false;
    }
    // Compile, run top level and draw the first frame before replacing the saved source.
    error="Shell failed. Check serial log";
    if (!startShell(data,count)) { shellError=true; return false; }
    error="Cannot save to flash";
    Preferences nv;
    if (!nv.begin("arkdesk",false,"desks")) { stopShell(); return false; }
    const bool saved=nv.putBytes("active",data,count)==count;
    nv.end();
    if (!saved) { stopShell(); return false; }
    active=next;
    error=nullptr;
    return true;
}
} // namespace Desk

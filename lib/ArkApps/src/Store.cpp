#include <ArkOS.h>
#include <Storage.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <mbedtls/sha256.h>
#include "Store.h"
#include "ZsaSH.h"

namespace Desk {
Store store;
// Preserve protocol replies for SYA! and translate only on the local screen.
const char* packageMessage(const char* message) {
    if (!message || !Ark::russian()) return message;
    static const struct {const char *en,*ru;} errors[]={
        {"Response too large","Слишком большой ответ"}, {"Not enough memory","Недостаточно памяти"},
        {"Download failed. Retry.","Ошибка загрузки. Повторите попытку."}, {"Invalid catalog","Ошибка каталога"},
        {"Invalid .adesk","Повреждён .adesk"}, {"Integrity check failed","Нарушена целостность пакета"},
        {"Shell failed. Check serial log","Сбой оболочки. Проверьте журнал USB"},
        {"Cannot save to flash","Ошибка записи во flash"}, {"Cannot save to microSD","Ошибка записи на microSD"},
        {"Session memory full","Нет места в ОЗУ"}, {"Remove an app first","Сначала удалите приложение"},
        {"App failed its startup check","Ошибка при запуске приложения"}
    };
    for (auto& e:errors) if (!strcmp(message,e.en)) return e.ru;
    return message;
}
namespace {
// Public, read-only object URLs. No API key or database credentials on devices.
const char* const origins[]={
    "https://givdayvbxjlhbtkowucf.supabase.co/storage/v1/object/public/arkos-desktops/v3/",
    "https://urlsafe.github.io/ArkOS/desktops/v3/"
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
        if (s.applications) base="https://urlsafe.github.io/ArkOS/apps/";
        char url[180];
        if (s.item) snprintf(url,sizeof url,"%s%s.%s",base,s.item->id,s.applications?"apa":"adesk");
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
        if (!ok) {
            s.error="Download failed. Retry.";
            if (s.applications) break;
            continue;
        }
        s.buffer[s.size]=0;
        if (!s.item && !catalog(s.buffer,s.size,s.list,s.applications)) s.error="Invalid catalog";
        break;
    }
    s.done.store(true);
    vTaskDelete(nullptr);
}
} // namespace

bool Store::start(const Item* selected,bool apps) {
    applications=apps;
    done.store(false);
    item=selected;
    return xTaskCreate(download,apps?"apa":"adesk",12288,this,1,nullptr)==pdPASS;
}

bool Store::verify(const char* data,size_t count,const Profile& profile,const char* usbHash) const {
    uint8_t digest[32]; char hash[65];
    if (mbedtls_sha256_ret(reinterpret_cast<const uint8_t*>(data),count,digest,0)) return false;
    for (int i=0;i<32;++i) snprintf(hash+2*i,3,"%02x",digest[i]);
    return usbHash ? !strcmp(hash,usbHash) : item && matches(*item,profile,count,hash);
}

bool Store::load() {
    active=Profile{};
    size=0;
    Ark::Records nv;
    if (!nv.begin("arkdesk",true,"desks")) return false;
    size=nv.getBytesLength("active");
    const bool ok=size && size<=MaxFile && nv.getBytes("active",buffer,size)==size;
    nv.end();
    return ok && parse(buffer,size,active);
}

bool Store::selected() const {
    Ark::Records nv;
    if (!nv.begin("arkdesk",true,"desks")) return false;
    bool chosen=nv.getBytesLength("chosen")!=0;
    nv.end(); return chosen;
}

bool Store::install(const char* data, size_t count, const char* usbHash) {
    shellError=false;
    Profile next{};
    error="Invalid .adesk";
    if (!parse(data,count,next)) return false;
    if (item || usbHash) {
        error="Integrity check failed";
        if (!verify(data,count,next,usbHash)) return false;
    }
    // Compile, run top level and draw the first frame before replacing the saved source.
    error="Shell failed. Check serial log";
    if (!startShell(data,count)) { shellError=true; return false; }
    error=Ark::Storage::card()?"Cannot save to microSD":Ark::Storage::temporary()?"Session memory full":"Cannot save to flash";
    const bool saved=ZsaSH::save("active",data,count);
    if (!saved) { stopShell(); return false; }
    // Distinguish an empty Installer on first use from a lost desktop later.
    if (!selected()) {
        Ark::Records nv;
        const uint8_t chosen=1;
        if (nv.begin("arkdesk",false,"desks")) {
            if (!nv.putBytes("chosen",&chosen,1)) Serial.println("[installer] Could not record selection");
            nv.end();
        }
    }
    active=next;
    error=nullptr;
    return true;
}
} // namespace Desk

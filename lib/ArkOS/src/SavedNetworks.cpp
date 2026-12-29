#include "internal/SavedNetworks.h"
#include "Storage.h"
#if defined(ARDUINO_ARCH_ESP32) || defined(ARK_GCM_TEST)
#include <Arduino.h>
#include <Preferences.h>
#ifdef ARK_GCM_TEST
#include <NetworkFixture.h>
#else
#include <esp_spiffs.h>
#include <esp_partition.h>
#endif
#include <mbedtls/gcm.h>
#include <mbedtls/platform_util.h>
#include <cstdio>
#include <unistd.h>

namespace Ark { namespace SavedNetworks {
namespace {
// Two authenticated generations. The previous file remains usable after an
// interrupted write. The independent random key never goes into the files.
#ifdef ARK_GCM_TEST
constexpr const char* paths[]={".pio/host/wifi0.enc",".pio/host/wifi1.enc"};
#else
constexpr const char* paths[]={"/arknet/wifi0.enc","/arknet/wifi1.enc"};
#endif
constexpr const char* names[]={"wifi0","wifi1"};
struct Network { char ssid[33], pass[65]; };
struct List { uint32_t serial; Network entries[4]; };
struct Record { uint8_t nonce[12], tag[16], cipher[sizeof(List)]; };
struct Vault {
    mbedtls_gcm_context ctx;
    List list{};
    Vault() { mbedtls_gcm_init(&ctx); }
    ~Vault() { mbedtls_gcm_free(&ctx); mbedtls_platform_zeroize(&list,sizeof list); }
    bool open(bool create) {
        if (Storage::temporary()) return false;
        Preferences nv;
        if (!nv.begin("arkui",!create,nullptr)) return false;
        uint8_t key[32]{};
        bool ok=false;
        if (nv.getBytesLength("netkey")==sizeof key) ok=nv.getBytes("netkey",key,sizeof key)==sizeof key;
        else if (create && !nv.getBytesLength("netkey")) {
            // save() is called only while Wi-Fi is active (hardware entropy).
            esp_fill_random(key,sizeof key);
            ok=nv.putBytes("netkey",key,sizeof key)==sizeof key;
        }
        bool imported=nv.getBytesLength("sdnet")!=0;
        nv.end();
        ok=ok && mbedtls_gcm_setkey(&ctx,MBEDTLS_CIPHER_ID_AES,key,256)==0;
        mbedtls_platform_zeroize(key,sizeof key);
        if (!ok) return false;
        Records sd;
        bool card=Storage::card();
        if (card && !sd.begin("network",false,nullptr)) return false;
        bool fromCard=card && (sd.getBytesLength(names[0]) || sd.getBytesLength(names[1]));
        bool local=!fromCard && (!card || !imported) && mount(create && !card);
        if (!card && !local) return false;
        Record latest{};
        for (unsigned i=0;i<2;++i) {
            Record r{};
            bool full=false;
            if (fromCard) full=sd.getBytes(names[i],&r,sizeof r)==sizeof r;
            else if (local) {
                FILE* f=fopen(paths[i],"rb");
                if (!f) continue;
                full=fread(&r,1,sizeof r,f)==sizeof r && fgetc(f)==EOF;
                fclose(f);
            }
            List plain{};
            if (full && !mbedtls_gcm_auth_decrypt(&ctx,sizeof plain,r.nonce,12,nullptr,0,r.tag,16,r.cipher,(uint8_t*)&plain)
                    && plain.serial>list.serial) {
                list=plain;
                if (card && local) latest=r;
            }
            mbedtls_platform_zeroize(&plain,sizeof plain);
        }
        // Pick the newest authenticated generation before writing the first SD
        // file. An interrupted import must never pin an older credential set.
        if (card && local && list.serial && sd.putBytes(names[list.serial%2],&latest,sizeof latest)!=sizeof latest) return false;
        if (card && !imported && (fromCard || list.serial || create)) {
            uint8_t marker=1;
            if (!nv.begin("arkui",false,nullptr)) return false;
            bool saved=nv.putBytes("sdnet",&marker,1)==1;
            nv.end();
            if (!saved) return false;
        }
        return true;
    }
    static bool mount(bool create) {
#ifdef ARK_GCM_TEST
        (void)create; return true;
#else
        static bool mounted=false;
        if (mounted) return true;
        esp_vfs_spiffs_conf_t cfg{};
        cfg.base_path="/arknet"; cfg.partition_label="spiffs"; cfg.max_files=2;
        if (esp_vfs_spiffs_register(&cfg)==ESP_OK) return mounted=true;
        if (!create) return false;
        // Never autoformat an existing filesystem or an unreadable partition.
        auto p=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_SPIFFS,"spiffs");
        if (!p) return false;
        uint8_t block[512];
        for (size_t i=0;i<p->size;i+=sizeof block) {
            if (esp_partition_read(p,i,block,sizeof block)!=ESP_OK) return false;
            for (auto b:block) if (b!=255) return false;
        }
        cfg.format_if_mount_failed=true;
        mounted=esp_vfs_spiffs_register(&cfg)==ESP_OK;
        return mounted;
#endif
    }
    bool commit() {
        Record r;
        if (!++list.serial) return false;
        esp_fill_random(r.nonce,sizeof r.nonce);
        if (mbedtls_gcm_crypt_and_tag(&ctx,MBEDTLS_GCM_ENCRYPT,sizeof list,r.nonce,12,nullptr,0,
                                      (uint8_t*)&list,r.cipher,16,r.tag)) return false;
        if (Storage::card()) {
            Records sd;
            return sd.begin("network",false,nullptr) && sd.putBytes(names[list.serial%2],&r,sizeof r)==sizeof r;
        }
        FILE* f=fopen(paths[list.serial%2],"wb");
        if (!f) return false;
        bool ok=fwrite(&r,1,sizeof r,f)==sizeof r && fflush(f)==0;
        return fclose(f)==0 && ok;
    }
};
}
bool save(const char* ssid,const char* pass) {
    Vault v;
    if (!ssid || !pass || !*ssid || strlen(ssid)>32 || strlen(pass)>64 || !v.open(true)) return false;
    Network* n=v.list.entries;
    if (!strcmp(n->ssid,ssid) && !strcmp(n->pass,pass)) return true;
    int i=0;
    while (i<3 && strcmp(n[i].ssid,ssid)) ++i;
    for (;i>0;--i) n[i]=n[i-1];
    *n=Network{}; strcpy(n->ssid,ssid); strcpy(n->pass,pass);
    return v.commit();
}
bool load(unsigned slot,char* ssid,char* pass) {
    Vault v;
    if (slot>=4 || !v.open(false)) return false;
    auto& n=v.list.entries[slot];
    if (!n.ssid[0] || n.ssid[32] || n.pass[64]) return false;
    strcpy(ssid,n.ssid); strcpy(pass,n.pass); return true;
}
bool clear() {
    if (Storage::temporary()) return false;
    Preferences nv;
    if (!nv.begin("arkui",false,nullptr)) return false;
    bool ok=!nv.getBytesLength("netkey") || nv.remove("netkey");
    nv.end();
    if (ok && Vault::mount(false)) for (auto path:paths) unlink(path);
    if (ok && Storage::card()) {
        Records sd;
        return sd.begin("network",false,nullptr) && sd.remove(names[0]) && sd.remove(names[1]);
    }
    return ok;
}
} }
#else
namespace Ark { namespace SavedNetworks {
bool save(const char*,const char*) { return false; }
bool load(unsigned,char*,char*) { return false; }
bool clear() { return true; }
} }
#endif

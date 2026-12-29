#include "Storage.h"
#include <Arduino.h>
#include <cstdio>
#include <cstring>
#include <memory>
#include <sys/stat.h>
#include <cerrno>
#ifdef _WIN32
#include <direct.h>
#endif
#ifdef ARK_GCM_TEST
#include <mbedtls/md.h>
#endif

#ifdef ARDUINO_ARCH_ESP32
#include <bootloader_random.h>
#ifdef ARKOS_PLUS2_SD
#include <SD.h>
#include <SPI.h>
#else
#include <driver/sdspi_host.h>
#include <esp_vfs_fat.h>
#include <sdmmc_cmd.h>
#endif
#include <mbedtls/md.h>
#if defined(ARKOS_SD_CS)
#define ARK_HAS_SD
#elif defined(ARKOS_CARDPUTER)
#define ARK_HAS_SD
#define ARKOS_SD_CS 12
#define ARKOS_SD_CLK 40
#define ARKOS_SD_MOSI 14
#define ARKOS_SD_MISO 39
#elif defined(ARKOS_TEMBED)
#define ARK_HAS_SD
#define ARKOS_SD_CS 39
#define ARKOS_SD_CLK 40
#define ARKOS_SD_MOSI 41
#define ARKOS_SD_MISO 38
#elif defined(ARKOS_WAVESHARE)
#define ARK_HAS_SD
#define ARKOS_SD_CS 38
#define ARKOS_SD_CLK 36
#define ARKOS_SD_MOSI 35
#define ARKOS_SD_MISO 37
#elif defined(ARKOS_S3_16MB) || defined(ARKOS_BUTTON_S3)
#define ARK_HAS_SD
#define ARKOS_SD_CS 40
#define ARKOS_SD_CLK 39
#define ARKOS_SD_MOSI 38
#define ARKOS_SD_MISO 47
#elif defined(ARKOS_BUTTON_BOARD)
#define ARK_HAS_SD
#define ARKOS_SD_CS 13
#define ARKOS_SD_CLK 14
#define ARKOS_SD_MOSI 4
#define ARKOS_SD_MISO 34
#elif !defined(ARKOS_STICK)
#define ARK_HAS_SD
#define ARKOS_SD_CS 5
#define ARKOS_SD_CLK 18
#define ARKOS_SD_MOSI 23
#define ARKOS_SD_MISO 19
#endif
#endif

namespace Ark {
namespace {
bool mounted=false, selected=false, temporaryOnly=false;
constexpr size_t tagSize=32, maxBytes=16384;
// No card: allow a short demo without writing stale data to a second store.
struct Entry {
    char space[16]{}, key[16]{};
    size_t size=0;
    std::unique_ptr<uint8_t[]> bytes;
};
Entry session[24];
size_t used=0;
Entry* lookup(const char* ns,const char* key,bool create=false) {
    Entry* empty=nullptr;
    for (auto& e:session) {
        if (!e.size) empty=&e;
        else if (!strcmp(e.space,ns) && !strcmp(e.key,key)) return &e;
    }
    return create?empty:nullptr;
}
char root[64];
#ifdef ARK_HAS_SD
static_assert(ARKOS_SD_CS!=ARKOS_SD_CLK && ARKOS_SD_CS!=ARKOS_SD_MOSI && ARKOS_SD_CS!=ARKOS_SD_MISO &&
              ARKOS_SD_CLK!=ARKOS_SD_MOSI && ARKOS_SD_CLK!=ARKOS_SD_MISO && ARKOS_SD_MOSI!=ARKOS_SD_MISO,
              "microSD requires four distinct pins");
constexpr const char* volume="/sd/ArkOS";
bool mountCard() {
#ifdef ARKOS_PLUS2_SD
    // Keep the ESP-IDF SPI/DMA driver out of this IRAM-constrained profile.
    // Arduino SD still mounts FAT through VFS, with no automatic formatting.
    static SPIClass bus(VSPI);
    bus.begin(ARKOS_SD_CLK,ARKOS_SD_MISO,ARKOS_SD_MOSI,ARKOS_SD_CS);
    if (SD.begin(ARKOS_SD_CS,bus,10000000,"/sd",3,false)) return true;
    SD.end(); bus.end(); return false;
#else
    // M5GFX on Cardputer and classic TFT_eSPI button boards drive SPI3.
#if defined(ARKOS_CARDPUTER) || (defined(ARKOS_BUTTON_BOARD) && !defined(ARKOS_BUTTON_S3))
    constexpr auto controller=SPI2_HOST;
#else
    constexpr auto controller=SPI3_HOST;
#endif
    spi_bus_config_t bus{};
    bus.sclk_io_num=ARKOS_SD_CLK; bus.mosi_io_num=ARKOS_SD_MOSI; bus.miso_io_num=ARKOS_SD_MISO;
    bus.quadwp_io_num=bus.quadhd_io_num=-1;
    sdmmc_host_t host=SDSPI_HOST_DEFAULT();
    host.slot=controller; host.max_freq_khz=10000;
    sdspi_device_config_t dev=SDSPI_DEVICE_CONFIG_DEFAULT();
    dev.host_id=controller; dev.gpio_cs=gpio_num_t(ARKOS_SD_CS);
    esp_vfs_fat_mount_config_t opts{};
    opts.format_if_mount_failed=false; opts.max_files=3;
    sdmmc_card_t* card=nullptr;
    if (spi_bus_initialize(controller,&bus,SPI_DMA_CH_AUTO)!=ESP_OK) return false;
    if (esp_vfs_fat_sdspi_mount("/sd",&host,&dev,&opts,&card)==ESP_OK) return true;
    spi_bus_free(controller); return false;
#endif
}
#endif
#if defined(ARK_HAS_SD) || defined(ARK_GCM_TEST)
uint8_t secret[32];
bool authenticate(const char* path,const void* data,size_t size,uint8_t* tag) {
    mbedtls_md_context_t ctx;
    mbedtls_md_init(&ctx);
    bool ok=!mbedtls_md_setup(&ctx,mbedtls_md_info_from_type(MBEDTLS_MD_SHA256),1) &&
        !mbedtls_md_hmac_starts(&ctx,secret,sizeof secret) &&
        !mbedtls_md_hmac_update(&ctx,(const uint8_t*)path,strlen(path)+1) &&
        !mbedtls_md_hmac_update(&ctx,(const uint8_t*)data,size) && !mbedtls_md_hmac_finish(&ctx,tag);
    mbedtls_md_free(&ctx); return ok;
}
#endif
#ifdef ARK_HAS_SD
bool identify(bool create) {
    Preferences nv;
    if (!nv.begin("arkui",!create,nullptr)) return false;
    auto n=nv.getBytesLength("cardkey");
    bool ok=false;
    if (n==sizeof secret) ok=nv.getBytes("cardkey",secret,n)==n;
    else if (!n && create) {
        // Before RF, audio and application tasks start.
        bootloader_random_enable(); esp_fill_random(secret,sizeof secret); bootloader_random_disable();
        ok=nv.putBytes("cardkey",secret,sizeof secret)==sizeof secret;
    }
    nv.end();
    uint8_t id[tagSize];
    if (!ok || !authenticate("ArkOS volume","",0,id)) return false;
    snprintf(root,sizeof root,"/sd/ArkOS/%02x%02x%02x%02x%02x%02x%02x%02x",id[0],id[1],id[2],id[3],id[4],id[5],id[6],id[7]);
    return true;
}
#elif defined(ARK_STORAGE_TEST)
#include <CardFixture.h>
#else
bool authenticate(const char*,const void*,size_t,uint8_t*) { return false; }
#endif
bool valid(const char* key) {
    return key && *key && strlen(key)<=15 && strspn(key,"abcdefghijklmnopqrstuvwxyz0123456789_")==strlen(key);
}
using Path=char[112];
bool locate(Path& path,const char* ns,const char* key,bool recover=true) {
    if (!valid(key)) return false;
    snprintf(path,sizeof path,"%s/%s/%s.bin",root,ns,key);
    struct stat st;
    if (recover && stat(path,&st)!=0 && errno==ENOENT) strcat(path,".bak");
    return true;
}
bool eraseFile(const char* path) { return ::remove(path)==0 || errno==ENOENT; }
bool directory(const char* path) {
    struct stat st;
    if (!stat(path,&st)) return S_ISDIR(st.st_mode);
#ifdef _WIN32
    return !_mkdir(path);
#else
    return !mkdir(path,0700);
#endif
}
bool migrate(const char* ns,const char* partition,const char* const* keys,size_t count) {
    Records card;
    if (!card.begin(ns,false,partition)) return false;
    Preferences old;
    if (!old.begin(ns,true,partition)) return true;
    bool ok=true;
    for (size_t i=0;i<count && ok;++i) {
        const char* key=keys[i];
        const size_t n=old.getBytesLength(key);
        if (!n || n>maxBytes || card.getBytesLength(key)) continue;
        std::unique_ptr<uint8_t[]> data(new(std::nothrow) uint8_t[n]);
        ok=data && old.getBytes(key,data.get(),n)==n && card.putBytes(key,data.get(),n)==n;
    }
    old.end(); return ok;
}
}
namespace Storage {
bool card() { return selected; }
bool temporary() { return temporaryOnly; }
bool busReserved() { return mounted; }
const char* name() { return selected?"microSD":temporaryOnly?"RAM":"Flash"; }
void probe() {
#if defined(ARK_HAS_SD) || defined(ARK_STORAGE_TEST)
#ifdef ARK_HAS_SD
    if (ESP.getEfuseMac()==0x534f4b524102ULL) return; // Studio has a virtual flash only
#endif
    if (!mounted) mounted=mountCard();
    struct stat st;
    selected=mounted && identify(false) && !stat(root,&st) && S_ISDIR(st.st_mode);
    temporaryOnly=!selected;
#endif
}
void start() {
#if defined(ARK_HAS_SD) || defined(ARK_STORAGE_TEST)
    if (!mounted) return;
    if (!selected && (!identify(true) || !directory(volume) || !directory(root))) return;
    selected=true; temporaryOnly=false;
    // The device owns the import flag. A second card, or a removed record,
    // must not repopulate the store from a stale pre-migration snapshot.
    Preferences policy;
    if (!policy.begin("arkui",false,nullptr)) return;
    if (policy.getBytesLength("sdimport")) { policy.end(); return; }
    Records ui;
    if (!ui.begin("arkui",false,nullptr)) { policy.end(); return; }
    uint8_t marker=1;
    if (ui.getBytesLength("migrated")) {
        if (ui.getBytes("migrated",&marker,1)==1 && marker==1) policy.putBytes("sdimport",&marker,1);
        policy.end(); return;
    }
    const char* const apps[]={"app0","app1","app2","app3","app4","app5","prev_app0","prev_app1","prev_app2","prev_app3","prev_app4","prev_app5"};
    const char* const desk[]={"active","prev_active","chosen"};
    const char* const settings[]={"lang","look","local","forecast","idle","services","last","setup"};
    marker=1;
    if (!migrate("arkapps","desks",apps,12) || !migrate("arkdesk","desks",desk,3) ||
        !migrate("arkui",nullptr,settings,8) || ui.putBytes("migrated",&marker,1)!=1 ||
        policy.putBytes("sdimport",&marker,1)!=1)
        Serial.println("[storage] Incomplete microSD import. Check card and free space.");
    policy.end();
#endif
}
}

bool Records::begin(const char* ns,bool read,const char* partition) {
    space=nullptr;
    if (!Storage::card() && !Storage::temporary()) return flash.begin(ns,read,partition);
    if (!valid(ns)) return false;
    space=ns; readOnly=read;
    if (Storage::temporary()) return true;
    Path dir; snprintf(dir,sizeof dir,"%s/%s",root,space);
    return read || directory(dir);
}
void Records::end() { if (!space) flash.end(); space=nullptr; }
size_t Records::getBytesLength(const char* key) {
    if (!space) return flash.getBytesLength(key);
    if (Storage::temporary()) {
        auto e=valid(key)?lookup(space,key):nullptr;
        return e?e->size:0;
    }
    Path p; struct stat st;
    if (!locate(p,space,key) || stat(p,&st) || !S_ISREG(st.st_mode)) return 0;
    if (st.st_size<=tagSize || st.st_size>maxBytes+tagSize) return maxBytes+1;
    return size_t(st.st_size)-tagSize;
}
size_t Records::getBytes(const char* key,void* dst,size_t n) {
    if (!space) return flash.getBytes(key,dst,n);
    if (Storage::temporary()) {
        auto e=valid(key)?lookup(space,key):nullptr;
        if (!e || n!=e->size) return 0;
        memcpy(dst,e->bytes.get(),n); return n;
    }
    Path p;
    if (!n || n>maxBytes || !locate(p,space,key)) return 0;
    FILE* f=fopen(p,"rb"); if (!f) return 0;
    uint8_t actual[tagSize], expected[tagSize];
    bool ok=fread(actual,1,tagSize,f)==tagSize && fread(dst,1,n,f)==n && fgetc(f)==EOF && !ferror(f);
    fclose(f);
    locate(p,space,key,false);
    if (ok && authenticate(p,dst,n,expected)) {
        uint8_t diff=0;
        for (size_t i=0;i<tagSize;++i) diff|=actual[i]^expected[i];
        if (!diff) return n;
    }
    memset(dst,0,n); return 0;
}
size_t Records::putBytes(const char* key,const void* src,size_t n) {
    if (!space) return flash.putBytes(key,src,n);
    if (Storage::temporary()) {
        auto e=valid(key)?lookup(space,key,true):nullptr;
        if (!e || !n || readOnly || n>maxBytes || used-e->size+n>24576) return 0;
        std::unique_ptr<uint8_t[]> bytes(new(std::nothrow) uint8_t[n]);
        if (!bytes) return 0;
        memcpy(bytes.get(),src,n); used=used-e->size+n;
        strcpy(e->space,space); strcpy(e->key,key); e->size=n; e->bytes.swap(bytes);
        return n;
    }
    Path path,tmp,backup;
    uint8_t tag[tagSize];
    if (readOnly || !n || n>maxBytes || !locate(path,space,key,false) || !authenticate(path,src,n,tag)) return 0;
    strcpy(tmp,path); strcat(tmp,".tmp"); strcpy(backup,path); strcat(backup,".bak");
    FILE* f=fopen(tmp,"wb"); if (!f) return 0;
    bool ok=fwrite(tag,1,tagSize,f)==tagSize && fwrite(src,1,n,f)==n && !fflush(f);
    if (fclose(f) || !ok) { eraseFile(tmp); return 0; }
    struct stat st;
    if (!stat(path,&st)) {
        if (!eraseFile(backup) || rename(path,backup)) return 0;
    } else if (errno!=ENOENT) return 0;
    if (rename(tmp,path)) { rename(backup,path); return 0; }
    eraseFile(backup); return n;
}
bool Records::remove(const char* key) {
    if (!space) return flash.remove(key);
    if (Storage::temporary()) {
        if (readOnly || !valid(key)) return false;
        auto e=lookup(space,key);
        if (e) { used-=e->size; *e=Entry{}; }
        return true;
    }
    Path p;
    if (readOnly || !locate(p,space,key,false)) return false;
    size_t n=strlen(p);
    strcpy(p+n,".bak"); if (!eraseFile(p)) return false;
    strcpy(p+n,".tmp"); if (!eraseFile(p)) return false;
    p[n]=0; return eraseFile(p);
}
}

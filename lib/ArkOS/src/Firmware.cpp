#include "Firmware.h"
#if defined(ARDUINO_ARCH_ESP32) && (defined(ARKOS_STICK) || defined(ARKOS_S3_16MB))
#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>
#if CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
#define ARK_DUAL_OTA
// The Arduino core would otherwise accept a new image before setup() runs.
extern "C" bool verifyRollbackLater() { return true; }
#endif
#endif

namespace Ark { namespace Firmware {
const char* target() {
#if defined(ARKOS_PLUS2)
    return "ArkOS-target:stickc-plus2;";
#elif defined(ARKOS_STICKS3)
    return "ArkOS-target:sticks3;";
#elif defined(ARKOS_S3_16MB)
    return "ArkOS-target:s3-16mb-ili9341;";
#else
    return "ArkOS-target:single-slot;";
#endif
}
#ifdef ARK_DUAL_OTA
namespace {
const esp_partition_t* next=nullptr;
esp_ota_handle_t handle;
mbedtls_sha256_context sha;
size_t remaining=0, matched=0;
bool compatible=false;
}
bool dual() {
    auto slot=esp_ota_get_next_update_partition(nullptr);
    return slot && slot!=esp_ota_get_running_partition();
}
bool pending() {
    esp_ota_img_states_t state;
    return esp_ota_get_state_partition(esp_ota_get_running_partition(),&state)==ESP_OK &&
           state==ESP_OTA_IMG_PENDING_VERIFY;
}
bool confirm() { return esp_ota_mark_app_valid_cancel_rollback()==ESP_OK; }
void reject() {
    if (pending()) esp_ota_mark_app_invalid_rollback_and_reboot();
}
bool begin(size_t length) {
    if (next || !length || !dual() || pending()) return false;
    auto slot=esp_ota_get_next_update_partition(nullptr);
    if (length>slot->size || esp_ota_begin(slot,length,&handle)!=ESP_OK) return false;
    next=slot; remaining=length; matched=0; compatible=false;
    mbedtls_sha256_init(&sha);
    if (mbedtls_sha256_starts_ret(&sha,0)) { cancel(); return false; }
    return true;
}
bool append(const uint8_t* data,size_t n) {
    if (!next || n>remaining || esp_ota_write(handle,data,n)!=ESP_OK || mbedtls_sha256_update_ret(&sha,data,n)) return false;
    const char* marker=target();
    for (size_t i=0;i<n && !compatible;++i) {
        matched=data[i]==marker[matched]?matched+1:size_t(data[i]==marker[0]);
        compatible=!marker[matched];
    }
    remaining-=n; return true;
}
bool finish(const char* expected) {
    uint8_t digest[32]; char hex[65];
    if (!next || remaining || !compatible || mbedtls_sha256_finish_ret(&sha,digest)) { cancel(); return false; }
    for (int i=0;i<32;++i) snprintf(hex+2*i,3,"%02x",digest[i]);
    if (strcmp(hex,expected)) { cancel(); return false; }
    auto slot=next; next=nullptr;
    mbedtls_sha256_free(&sha);
    return esp_ota_end(handle)==ESP_OK && esp_ota_set_boot_partition(slot)==ESP_OK;
}
void cancel() {
    if (next) { esp_ota_abort(handle); next=nullptr; mbedtls_sha256_free(&sha); }
}
#else
bool dual() { return false; }
bool pending() { return false; }
bool confirm() { return false; }
void reject() {}
bool begin(size_t) { return false; }
bool append(const uint8_t*,size_t) { return false; }
bool finish(const char*) { return false; }
void cancel() {}
#endif
} }

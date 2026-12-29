#pragma once
#include <esp_err.h>
#include <string>
#include <cassert>

struct esp_partition_t { unsigned size; };
using esp_ota_handle_t=int;
enum esp_ota_img_states_t { ESP_OTA_IMG_VALID, ESP_OTA_IMG_PENDING_VERIFY, ESP_OTA_IMG_INVALID };
namespace ota {
inline esp_partition_t active{1024}, next{1024};
inline esp_ota_img_states_t state=ESP_OTA_IMG_VALID;
inline std::string bytes;
inline bool open=false,selected=false,valid=true,single=false;
inline bool beginOk=true,writeOk=true,selectOk=true;
}
inline auto esp_ota_get_running_partition() { return &ota::active; }
inline auto esp_ota_get_next_update_partition(const esp_partition_t*) { return ota::single?&ota::active:&ota::next; }
inline int esp_ota_get_state_partition(const esp_partition_t* slot,esp_ota_img_states_t* s) {
    assert(slot==&ota::active); *s=ota::state; return ESP_OK;
}
inline int esp_ota_mark_app_valid_cancel_rollback() { ota::state=ESP_OTA_IMG_VALID; return ESP_OK; }
inline int esp_ota_mark_app_invalid_rollback_and_reboot() { ota::state=ESP_OTA_IMG_INVALID; return ESP_OK; }
inline int esp_ota_begin(const esp_partition_t* slot,size_t length,int* handle) {
    assert(!ota::open && slot==&ota::next && length<=slot->size);
    if (!ota::beginOk) return ESP_FAIL;
    ota::open=true; ota::bytes.clear(); *handle=12; return ESP_OK;
}
inline int esp_ota_write(int handle,const void* p,size_t n) {
    assert(ota::open && handle==12);
    if (!ota::writeOk) return ESP_FAIL;
    ota::bytes.append(static_cast<const char*>(p),n); return ESP_OK;
}
inline int esp_ota_abort(int handle) { assert(ota::open && handle==12); ota::open=false; return ESP_OK; }
inline int esp_ota_end(int handle) { esp_ota_abort(handle); return ota::valid?ESP_OK:ESP_FAIL; }
inline int esp_ota_set_boot_partition(const esp_partition_t* slot) {
    assert(slot==&ota::next && !ota::open);
    if (!ota::selectOk) return ESP_FAIL;
    ota::selected=true; return ESP_OK;
}

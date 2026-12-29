#include "ArkOS.h"
#include "internal/BootBoard.h"
#ifdef ARDUINO_ARCH_ESP32
#include <atomic>
#include <esp_flash.h>
#include <esp_freertos_hooks.h>
#include <esp_ota_ops.h>
#if defined(ARKOS_STICK) && !defined(ARKOS_BUTTON_BOARD)
#include <M5Unified.h>
#else
#include "internal/Cyd.h"
#include <esp32-hal-i2c.h>
#endif

namespace Ark { namespace Board {
bool pressed() {
#ifdef ARKOS_BUTTON_BOARD
    return digitalRead(ARK_A)==LOW;
#elif defined(ARKOS_CARDPUTER)
    return digitalRead(0)==LOW;
#elif defined(ARKOS_PLUS2) || defined(ARKOS_STICK_PLUS)
    return digitalRead(37)==LOW;
#elif defined(ARKOS_STICKS3)
    return digitalRead(11)==LOW;
#else
    return digitalRead(PIN_BOOT_BTN)==LOW;
#endif
}

const char* hardwareError() {
#ifdef ARKOS_FLASH_MB
    constexpr unsigned flashMB=ARKOS_FLASH_MB;
#elif defined(ARKOS_STICK)
    constexpr unsigned flashMB=8;
#elif defined(ARKOS_S3_16MB)
    constexpr unsigned flashMB=16;
#else
    constexpr unsigned flashMB=4;
#endif
    uint32_t bytes=0;
    if (esp_flash_get_physical_size(esp_flash_default_chip,&bytes)!=ESP_OK || bytes<(flashMB<<20))
        return Ark::tr("Flash unavailable or too small. Check the board profile.","Недостаточно flash. Проверьте профиль платы.");
    if (!ESP.getChipCores() || !getCpuFrequencyMhz()) return Ark::tr("CPU information unavailable.","Нет данных о процессоре.");
    if (os.freeHeap()<32768 || !heap_caps_check_integrity_all(false)) return Ark::tr("Low memory or damaged heap.","Нехватка или повреждение памяти.");
#ifdef ARKOS_BUTTON_BOARD
    if (os.display.width()<ARK_SCREEN_W || os.display.height()<ARK_SCREEN_H)
#else
    if (os.display.width()!=ARK_SCREEN_W || os.display.height()!=ARK_SCREEN_H)
#endif
        return Ark::tr("Display geometry mismatch. Check panel and rotation.","Проверьте размер и поворот экрана.");
#ifdef ARKOS_INSTALLER
    auto p=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_NVS,"desks");
    if (!p || p->size<131072 || p->size>bytes || p->address>bytes-p->size) return Ark::tr("Missing desktop partition. Flash the full Installer image.","Нет раздела оболочек. Запишите полный Installer.");
#endif
    return nullptr;
}

// The loop continues sampling BOOT while IDF reads the running app. This task owns no UI or Lua state.
static std::atomic<Image> result{Image::Pending};
static void verify(void*) {
    auto app=esp_ota_get_running_partition();
    uint8_t digest[32];
    result.store(!app ? Image::Unavailable : esp_partition_get_sha256(app,digest)==ESP_OK ? Image::Valid : Image::Invalid);
    vTaskDelete(nullptr);
}
void verifyImage() {
    if (xTaskCreate(verify,"app-check",6144,nullptr,1,nullptr)!=pdPASS) result.store(Image::Unavailable);
}
Image image() { return result.load(); }

// SafeMod remains active until reset. No task list or per-tick allocations are required.
static std::atomic<bool> idle[2];
static bool watched[2];
static uint8_t starved[2];
static bool idleTick() { idle[xPortGetCoreID()].store(true); return true; }
void watch() {
    for (unsigned i=0;i<portNUM_PROCESSORS;++i) {
        idle[i].store(false);
        watched[i]=esp_register_freertos_idle_hook_for_cpu(idleTick,i)==ESP_OK;
    }
}
const char* overload() {
    if (os.freeHeap()<24576) return Ark::tr("Critically low free memory.","Критически мало памяти.");
    for (unsigned i=0;i<portNUM_PROCESSORS;++i) {
        if (!watched[i]) continue;
        if (idle[i].exchange(false)) starved[i]=0;
        else if (++starved[i]>=3) return Ark::tr("A CPU core had no idle time for three checks.","Ядро загружено три проверки подряд.");
    }
    return nullptr;
}

#if defined(ARKOS_STICK) && !defined(ARKOS_BUTTON_BOARD)
#ifdef ARKOS_PLUS2_SD
bool openBus() { return false; } // GPIO32/33 are dedicated to the card, even if mounting failed.
#else
bool openBus() { return M5.Ex_I2C.isEnabled() && M5.Ex_I2C.begin(); }
#endif
bool present(uint8_t addr) { return M5.Ex_I2C.scanID(addr); }
bool read(uint8_t addr,uint8_t reg,uint8_t& v) { return M5.Ex_I2C.readRegister(addr,reg,&v,1,100000); }
bool write(uint8_t addr,uint8_t reg,uint8_t v) { return M5.Ex_I2C.writeRegister8(addr,reg,v,100000); }
void closeBus() { M5.Ex_I2C.release(); }
#else
#ifdef ARKOS_BUTTON_BOARD
constexpr int sda=ARKOS_AUX_RX,scl=ARKOS_AUX_TX;
#elif defined(ARKOS_S3_16MB)
constexpr int sda=41,scl=42;
#else
constexpr int sda=27,scl=22;
#endif
bool openBus() {
    if (i2cIsInit(0)) return false;
    pinMode(sda,INPUT); pinMode(scl,INPUT);
    // The optional external bus requires pull-ups. Leave an idle-low bus alone.
    return digitalRead(sda) && digitalRead(scl) && i2cInit(0,sda,scl,100000)==ESP_OK;
}
bool present(uint8_t addr) { return i2cWrite(0,addr,nullptr,0,25)==ESP_OK; }
bool read(uint8_t addr,uint8_t reg,uint8_t& v) {
    size_t count=0;
    return i2cWriteReadNonStop(0,addr,&reg,1,&v,1,25,&count)==ESP_OK && count==1;
}
bool write(uint8_t addr,uint8_t reg,uint8_t v) {
    const uint8_t bytes[]={reg,v};
    return i2cWrite(0,addr,bytes,sizeof bytes,25)==ESP_OK;
}
void closeBus() { i2cDeinit(0); }
#endif
} }
#else
#define ARKOS_BOOT_FIXTURE_IMPL
#include <BootFixture.h>
#endif

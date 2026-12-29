#include "ArkOS.h"
#if !defined(CONFIG_IDF_TARGET_ESP32S3) && !defined(ARKOS_BLE)
#include <BluetoothSerial.h>

namespace Ark {

static BluetoothSerial serialBT;

bool Bluetooth::start(const char* name) {
    if (!os.enabled(Feature::Bluetooth)) return false;
    if (!name || !*name || strlen(name) > 64 || _enabled) return false;
    if (!serialBT.begin(name)) {
        serialBT.end();
        return false;
    }
    serialBT.setTimeout(0);
    _enabled = true;
    return true;
}

void Bluetooth::stop() {
    if (_enabled) serialBT.end();
    _enabled = false;
}

bool Bluetooth::connected() const { return _enabled && serialBT.hasClient(); }
bool Bluetooth::disconnect() { return connected() && serialBT.disconnect(); }
int Bluetooth::available() const { return _enabled ? serialBT.available() : 0; }
int Bluetooth::read() { return _enabled ? serialBT.read() : -1; }
size_t Bluetooth::write(const uint8_t* data, size_t size) {
    return connected() && data && size ? serialBT.write(data, size) : 0;
}

}  // namespace Ark
#else
#include <NimBLEDevice.h>
#include <freertos/queue.h>

namespace {
// Nordic UART Service: write to RX, subscribe to TX notifications.
const char* const serviceId = "6e400001-b5a3-f393-e0a9-e50e24dcca9e";
NimBLEServer* server;
NimBLECharacteristic* tx;
QueueHandle_t input;
struct Receiver final : NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* rx, NimBLEConnInfo&) override {
        const auto bytes = rx->getValue();
        for (size_t i = 0; i < bytes.size(); ++i)
            if (!xQueueSend(input, bytes.data() + i, 0)) break;
    }
} receiver;
} // namespace

namespace Ark {
bool Bluetooth::start(const char* name) {
    if (!os.enabled(Feature::Bluetooth)) return false;
    if (_enabled || !name || !*name || strlen(name) > 29) return false;
    if (!input) input = xQueueCreate(256, 1);
    if (!input || !NimBLEDevice::init(name)) return false;
    xQueueReset(input);
    server = NimBLEDevice::createServer();
    server->advertiseOnDisconnect(true);
    auto service = server->createService(serviceId);
    auto rx = service->createCharacteristic("6e400002-b5a3-f393-e0a9-e50e24dcca9e",
        NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
    rx->setCallbacks(&receiver);
    tx = service->createCharacteristic("6e400003-b5a3-f393-e0a9-e50e24dcca9e", NIMBLE_PROPERTY::NOTIFY);
    service->start();
    auto ad = NimBLEDevice::getAdvertising();
    ad->enableScanResponse(true);
    _enabled = ad->addServiceUUID(serviceId) && ad->setName(name) && ad->start();
    if (!_enabled) NimBLEDevice::deinit(true);
    return _enabled;
}

void Bluetooth::stop() {
    if (!_enabled) return;
    server->advertiseOnDisconnect(false);
    NimBLEDevice::stopAdvertising();
    disconnect();
    // deinit(true) frees the server and characteristics even on a controller error.
    _enabled = false;
    NimBLEDevice::deinit(true);
    server = nullptr;
    tx = nullptr;
}
bool Bluetooth::connected() const { return _enabled && server->getConnectedCount(); }
bool Bluetooth::disconnect() {
    if (!connected()) return false;
    bool ok = true;
    for (auto handle : server->getPeerDevices()) ok &= server->disconnect(handle);
    return ok;
}
int Bluetooth::available() const { return _enabled ? uxQueueMessagesWaiting(input) : 0; }
int Bluetooth::read() {
    uint8_t byte;
    return _enabled && xQueueReceive(input, &byte, 0) ? int(byte) : -1;
}
size_t Bluetooth::write(const uint8_t* data, size_t size) {
    if (!connected() || !data) return 0;
    size_t sent = 0;
    while (sent < size) {
        const size_t n = min(size_t(20), size - sent);
        if (!tx->notify(data + sent, n)) break;
        sent += n;
    }
    return sent;
}
} // namespace Ark
#endif

#include "ArkOS.h"
#include <BluetoothSerial.h>

namespace Ark {

static BluetoothSerial serialBT;

bool Bluetooth::start(const char* name) {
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

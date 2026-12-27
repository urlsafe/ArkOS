#pragma once
#include <ArkOS.h>

// Optional module. It can run with any desktop and never logs network credentials.
class StatusLog final : public Ark::Module {
public:
    void begin() override {
        Serial.printf("[status] free heap: %u bytes\n", (unsigned)Ark::os.freeHeap());
    }

    void onEvent(const Ark::Event& event) override {
        const auto& wifi = Ark::os.wifi;
        switch (event.type) {
            case Ark::EventType::WifiChanged:
                Serial.printf("[status] Wi-Fi state: %u\n", (unsigned)wifi.state());
                break;
            case Ark::EventType::PingFinished:
                Serial.printf("[status] ping state: %u, time: %u ms\n", (unsigned)wifi.pingState(),
                              (unsigned)wifi.pingMs());
                break;
            case Ark::EventType::BluetoothChanged:
                Serial.printf("[status] Bluetooth: %s\n", Ark::os.bluetooth.connected() ? "connected" :
                              Ark::os.bluetooth.enabled() ? "listening" : "off");
                break;
            default: break;
        }
    }
};

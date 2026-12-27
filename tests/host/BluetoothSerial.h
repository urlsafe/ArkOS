#pragma once
inline bool client=false, startOk=true;
struct BluetoothSerial {
    bool begin(const char*) { return startOk; }
    void end() { client=false; }
    void setTimeout(int) {}
    bool hasClient() { return client; }
    bool disconnect() { client=false; return true; }
    int available() { return 1; }
    int read() { return 42; }
    size_t write(const uint8_t*, size_t len) { return len; }
};

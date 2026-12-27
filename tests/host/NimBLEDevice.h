#pragma once
#include <cassert>
#include <vector>
namespace NIMBLE_PROPERTY {enum {WRITE=1, WRITE_NR=2, NOTIFY=4};}
struct NimBLEConnInfo {};
struct NimBLECharacteristic;
struct NimBLECharacteristicCallbacks {
    virtual void onWrite(NimBLECharacteristic*, NimBLEConnInfo&) = 0;
};
struct NimBLECharacteristic {
    NimBLECharacteristicCallbacks* receiver=nullptr;
    std::vector<uint8_t> data;
    int sends=0, failAt=0;
    void setCallbacks(NimBLECharacteristicCallbacks* cb) {receiver=cb;}
    void receive() {NimBLEConnInfo info; receiver->onWrite(this,info);}
    auto getValue() {return data;}
    bool notify(const uint8_t* begin,size_t n) {
        assert(n && n<=20);
        if (++sends==failAt) return false;
        data.insert(data.end(),begin,begin+n);
        return true;
    }
};
inline NimBLECharacteristic bleRx, bleTx;
inline const char* nus="6e400001-b5a3-f393-e0a9-e50e24dcca9e";
struct NimBLEService {
    NimBLECharacteristic* createCharacteristic(const char* uuid,int props) {
        assert(!strncmp(uuid,nus,7) && !strcmp(uuid+8,nus+8));
        if (props==NIMBLE_PROPERTY::NOTIFY) {assert(uuid[7]=='3'); return &bleTx;}
        assert(uuid[7]=='2' && props==(NIMBLE_PROPERTY::WRITE|NIMBLE_PROPERTY::WRITE_NR));
        return &bleRx;
    }
    void start() {assert(bleRx.receiver);}
};
struct NimBLEServer {
    bool resume=false;
    std::vector<int> peers;
    void advertiseOnDisconnect(bool on) {resume=on;}
    NimBLEService* createService(const char* id) {
        assert(!strcmp(id,nus)); static NimBLEService service; return &service;
    }
    int getConnectedCount() {return int(peers.size());}
    auto getPeerDevices() {return peers;}
    bool disconnect(int peer) {
        peers.erase(std::find(peers.begin(),peers.end(),peer)); return true;
    }
};
inline NimBLEServer bleServer;
inline bool bleActive=false, bleAdvertiseOK=true;
struct NimBLEAdvertising {
    void enableScanResponse(bool on) {assert(on);}
    bool addServiceUUID(const char* id) {return !strcmp(id,nus);}
    bool setName(const char* name) {return !strcmp(name,"ArkOS");}
    bool start() {return bleAdvertiseOK;}
};
namespace NimBLEDevice {
inline bool init(const char*) {assert(!bleActive); bleActive=true; return true;}
inline NimBLEServer* createServer() {return &bleServer;}
inline NimBLEAdvertising* getAdvertising() {static NimBLEAdvertising ad; return &ad;}
inline void stopAdvertising() {assert(!bleServer.resume);}
inline void deinit(bool clear) {
    assert(bleActive && clear && bleServer.peers.empty());
    bleRx={}; bleTx={}; bleServer={}; bleActive=false;
}
}

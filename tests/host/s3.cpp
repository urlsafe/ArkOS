#include <ArkOS.h>
#include <internal/Touch.h>
#include <NimBLEDevice.h>
#include <driver/i2s.h>
using namespace Ark;
void ArkTouch::begin() {}
TouchEvent ArkTouch::poll(int16_t&,int16_t&) {return TouchEvent::None;}
struct Desk : Desktop {
    const char* name() const override {return "S3";}
    void begin() override {}
} desk;
void tick(unsigned dt=4) {ms+=dt; os.loop();}
int main() {
    os.begin(desk);
    auto& a=os.audio;
    i2sPinsOk=false;
    assert(!a.beep() && !i2sActive);
    i2sPinsOk=true;
    assert(a.beep(1000,100) && pcm.size()==512);
    assert(pcm[0]<0 && pcm[8]>0 && pcm[16]==pcm[0]);
    i2sFull=true; tick(); assert(pcm.size()==512);
    i2sFull=false; tick(); assert(pcm.size()==640);
    tick(92); assert(!i2sActive);
    assert(a.beep() && a.monitor(true) && !i2sActive && !a.beep());
    tick(24); assert(a.level()==50 && a.monitor(false));
    auto& bt=os.bluetooth;
    assert(!strcmp(bt.transport(),"BLE UART") && !bt.start(String(30,'x').c_str()));
    bleAdvertiseOK=false; assert(!bt.start() && !bleActive);
    bleAdvertiseOK=true; assert(bt.start() && bleServer.resume && !bt.connected());
    bleServer.peers={2,5}; assert(bt.connected());
    for (int i=0;i<300;i++) bleRx.data.push_back(uint8_t(i));
    bleRx.receive(); assert(bt.available()==256);
    for (int i=0;i<256;i++) assert(bt.read()==i);
    assert(bt.read()==-1);
    assert(bt.write(bleRx.data.data(),45)==45 && bleTx.sends==3);
    assert(std::equal(bleTx.data.begin(),bleTx.data.end(),bleRx.data.begin()));
    bleTx.failAt=5; assert(bt.write(bleRx.data.data(),45)==20);
    assert(bt.disconnect() && !bt.connected());
    bleServer.peers={7}; bleRx.receive(); bt.stop();
    assert(!bleActive && !bt.enabled() && bt.read()==-1);
    assert(bt.start() && bt.available()==0); bt.stop();
    puts("PASS: S3 I2S pins, DMA backpressure, stereo samples, mic, BLE NUS RX/TX, disconnect and restart (fake drivers)");
}

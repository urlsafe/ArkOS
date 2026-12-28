#include <internal/Touch.h>
#include <cassert>
bool pen = false;
int edge = 0, mosi = 0, cmd = 0, sample = 0, cutoff = -1, conversion = 0;
int px=160, py=170;
void digitalWrite(int pin,int v) {
    if(pin==PIN_TOUCH_CS && !v) { edge=0; conversion=0; }
    if(pin==PIN_TOUCH_MOSI) mosi=v;
    if(pin!=PIN_TOUCH_CLK || !v) return;
    edge++;
    if(edge<=8) cmd=2*cmd+mosi;
    if(edge==8) {
        if(conversion++==cutoff) pen=false;
        switch(cmd){
            case 0xB1: sample=pen?1100:0; break;
            case 0xC1: sample=pen?2900:4095; break;
            case 0xD1: sample=pen?map(py,0,239,ArkTouch::CAL_Y_MIN,ArkTouch::CAL_Y_MAX):0; break;
            case 0x91: case 0x90: sample=pen?map(px,0,319,ArkTouch::CAL_X_MIN,ArkTouch::CAL_X_MAX):4095; break;
            default: assert(false);
        }
        cmd=0;
    }
    if(edge==24) edge=0;
}
int digitalRead(int pin) {
    if(pin==PIN_TOUCH_IRQ) return !pen;
    assert(pin==PIN_TOUCH_MISO && edge>=10 && edge<=21);
    return (sample>>(21-edge))&1;
}
int main(){
    ArkTouch t; t.begin(); int16_t x,y;
    for(int k=0;k<13;k++) {
        ms+=100; pen=true; cutoff=-1;
        assert(t.poll(x,y)==TouchEvent::Down && abs(x-px)<=1 && abs(y-py)<=1);
        ms+=120; cutoff=k;
        assert(t.poll(x,y)==TouchEvent::Tap && abs(x-px)<=1 && abs(y-py)<=1);
    }
    ms+=100; pen=true; cutoff=-1; assert(t.poll(x,y)==TouchEvent::Down);
    px+=50; ms+=50; assert(t.poll(x,y)==TouchEvent::None);
    ms+=50; pen=false; assert(t.poll(x,y)==TouchEvent::Release);
    auto gesture = [&](int dx,int dy,unsigned duration) {
        ms+=40; pen=true; px=155; py=115; assert(t.poll(x,y)==TouchEvent::Down);
        px+=dx; py+=dy; ms+=20; assert(t.poll(x,y)==TouchEvent::None);
        ms+=duration-20; pen=false; return t.poll(x,y);
    };
    assert(gesture(-90,12,100)==TouchEvent::SwipeLeft);
    assert(gesture(80,5,230)==TouchEvent::SwipeRight);
    assert(gesture(5,80,230)==TouchEvent::SwipeDown && abs(y-115)<=1 && abs(x-155)<=1);
    assert(gesture(-4,-80,230)==TouchEvent::SwipeUp && abs(y-115)<=1);
    assert(gesture(2,80,1100)==TouchEvent::Release);
    assert(gesture(70,96,230)==TouchEvent::Release);
    assert(gesture(70,0,1200)==TouchEvent::Release);
    assert(gesture(7,4,42)==TouchEvent::Tap);
    puts("PASS: 13 release positions in XPT2046 sample burst, swipes, drag cancellation");
}

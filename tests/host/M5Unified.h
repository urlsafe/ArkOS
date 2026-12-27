#pragma once
#include <cassert>
#include <M5GFX.h>
namespace m5 {enum class board_t {board_M5StickCPlus2, board_M5StickS3};}
struct M5Fake {
    M5GFX Display;
    struct Button {
        bool click=false, hold=false;
        bool wasClicked() {bool result=click; click=false; return result;}
        bool wasHold() {bool result=hold; hold=false; return result;}
    } BtnA, BtnB;
    struct {
        bool enabled=false;
        int gain=0;
        bool begin() {enabled=true; return true;}
        void stop() {}
        void end() {enabled=false;}
        void setVolume(int v) {gain=v; assert(v<=190);}
        bool tone(int hz, int ms) {return enabled && gain && hz && ms;}
    } Speaker;
    struct {
        bool enabled=false;
        void end() {enabled=false;}
        bool isRecording() {return false;}
        bool record(int16_t* samples,int length,int rate) {
            enabled=true; assert(rate==16000 && length==320);
            samples[0]=-3000; samples[1]=3000;
            return true;
        }
    } Mic;
    struct Config {
        bool internal_imu, internal_rtc, output_power;
        int external_display_value;
        m5::board_t fallback_board;
    };
    Config config() {return {};}
    void begin(Config c) {
#ifdef ARKOS_PLUS2
        assert(c.fallback_board==m5::board_t::board_M5StickCPlus2);
#else
        assert(c.fallback_board==m5::board_t::board_M5StickS3);
#endif
    }
    void update() {}
};
inline M5Fake M5;

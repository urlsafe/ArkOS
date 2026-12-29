#include "Instruments.h"
#include "ArkOS.h"
#include "Storage.h"
#include "internal/BootBoard.h"
#include <cstdlib>
#ifdef ARDUINO_ARCH_ESP32
#include <driver/uart.h>
#endif

namespace Ark { namespace Instruments {
namespace {
char status[80]{};
bool gps=false, ir=false;
uint32_t started=0;
void message(const char* s) { snprintf(status,sizeof status,"%s",s); }
bool coordinate(const char* s,char side,int limit,double& value) {
    if (!*s || strspn(s,"0123456789.")!=strlen(s)) return false;
    char* end;
    double raw=strtod(s,&end);
    if (*end || raw>limit*100+59.99999) return false;
    int degrees=int(raw/100);
    double minutes=raw-degrees*100;
    if (minutes>=60 || (degrees==limit && minutes>0)) return false;
    value=(degrees+minutes/60)*((side=='S' || side=='W')?-1:1); return true;
}
#ifdef ARDUINO_ARCH_ESP32
// Shared accessory connector. Only one tool may claim it at a time.
#if defined(ARKOS_STICK_PLUS)
constexpr int rx=33,tx=9;
#elif defined(ARKOS_PLUS2)
constexpr int rx=33,tx=19;
#elif defined(ARKOS_CARDPUTER)
constexpr int rx=1,tx=44;
#elif defined(ARKOS_STICKS3)
constexpr int rx=9,tx=8;
#elif defined(ARKOS_S3_16MB)
constexpr int rx=41,tx=42;
#elif defined(ARKOS_BUTTON_BOARD)
constexpr int rx=ARKOS_AUX_RX,tx=ARKOS_AUX_TX;
#else
constexpr int rx=27,tx=22;
#endif
#ifndef ARKOS_PLUS2_SD
volatile unsigned edges=0;
void IRAM_ATTR pulse() { ++edges; }
char sentence[100]; unsigned used=0;
#endif
bool infrared() {
    // A fixed 38 kHz optical loopback burst, no learned codes or remote commands.
    // Use a separate LEDC timer from the LCD; leave IRAM for the radio stack.
    constexpr int channel=6;
    if (!ledcSetup(channel,38000,8)) return false;
    ledcWrite(channel,0); ledcAttachPin(tx,channel);
    for (int i=0;i<8;++i) {
        ledcWrite(channel,85); delayMicroseconds(600);
        ledcWrite(channel,0); delayMicroseconds(1000);
    }
    ledcDetachPin(tx); pinMode(tx,INPUT); return true;
}
#if !defined(ARKOS_STICK) || defined(ARKOS_RADIO_CS)
#ifdef ARKOS_RADIO_CS
constexpr int cs=ARKOS_RADIO_CS,clk=ARKOS_RADIO_CLK,mosi=ARKOS_RADIO_MOSI,miso=ARKOS_RADIO_MISO;
#elif defined(ARKOS_S3_16MB)
constexpr int cs=40,clk=39,mosi=38,miso=47;
#else
constexpr int cs=5,clk=18,mosi=23,miso=19; // empty microSD socket
#endif
uint8_t shift(uint8_t data) {
    uint8_t result=0;
    for (int i=7;i>=0;--i) {
        digitalWrite(mosi,(data>>i)&1); delayMicroseconds(2);
        digitalWrite(clk,HIGH); result=(result<<1)|digitalRead(miso); digitalWrite(clk,LOW);
    }
    return result;
}
int reg(uint8_t cmd,bool cc) {
    digitalWrite(cs,LOW);
    if (cc) for (int i=0;digitalRead(miso);++i) {
        if (i>=500) { digitalWrite(cs,HIGH); return -1; }
        delayMicroseconds(2);
    }
    shift(cmd); int val=shift(0); digitalWrite(cs,HIGH); return val;
}
void radio(bool cc) {
#if !defined(ARKOS_CUSTOM_PINS) || !defined(ARKOS_RADIO_CS)
    if (Storage::busReserved()) { message(tr("SPI in use by microSD","Шина SPI занята microSD")); return; }
#endif
    pinMode(cs,OUTPUT); digitalWrite(cs,HIGH); pinMode(miso,INPUT_PULLUP);
    pinMode(clk,OUTPUT); digitalWrite(clk,LOW); pinMode(mosi,OUTPUT);
    if (cc) {
        int part=reg(0xf0,true), version=reg(0xf1,true), state=reg(0xf5,true);
        if (part==0 && version>0 && version<255 && state>=0 && state<=22)
            snprintf(status,sizeof status,"CC1101 v%02X MARCSTATE %02X",version,state);
    } else {
        int width=reg(3,false), channel=reg(5,false), config=reg(0,false);
        if (width>=1 && width<=3 && channel<=125 && config<128 && width==reg(3,false))
            snprintf(status,sizeof status,"nRF24 CH %d AW %d CONFIG %02X",channel,width+2,config);
    }
    pinMode(cs,INPUT_PULLUP); pinMode(mosi,INPUT); pinMode(clk,INPUT); pinMode(miso,INPUT);
}
#endif
#endif
}
bool position(char* s,char* out,size_t n) {
    // RMC sentences, including GN and GP talkers. Validate before displaying.
    if (!s || s[0]!='$' || strlen(s)<12 || strncmp(s+3,"RMC,",4)) return false;
    char* star=strchr(s,'*');
    if (!star || strlen(star+1)!=2 || strspn(star+1,"abcdefABCDEF0123456789")!=2) return false;
    uint8_t sum=0;
    for (char* p=s+1;p<star;++p) sum^=*p;
    if (sum!=strtol(star+1,nullptr,16)) return false;
    char* fields[7]={s};
    for (int i=1;i<7;++i) {
        char* comma=strchr(fields[i-1],','); if (!comma) return false;
        *comma=0; fields[i]=comma+1;
    }
    char* end=strchr(fields[6],','); if (!end) return false; *end=0;
    double lat,lon;
    if (strcmp(fields[2],"A") || (strcmp(fields[4],"N") && strcmp(fields[4],"S")) ||
        (strcmp(fields[6],"E") && strcmp(fields[6],"W")) || !coordinate(fields[3],*fields[4],90,lat) ||
        !coordinate(fields[5],*fields[6],180,lon)) return false;
    snprintf(out,n,"GPS %.5f, %.5f",lat,lon); return true;
}
const char* result() { return status; }
void stop() {
#if defined(ARDUINO_ARCH_ESP32) && !defined(ARKOS_PLUS2_SD)
    if (gps) { uart_driver_delete(UART_NUM_1); pinMode(rx,INPUT); }
    if (ir) { detachInterrupt(rx); pinMode(rx,INPUT); }
#endif
    gps=ir=false;
}
void run(Test test) {
    stop(); started=millis(); message(tr("Not detected","Не обнаружено"));
#ifdef ARKOS_PLUS2_SD
    if (test==Test::Bus || test==Test::GPS || test==Test::InfraredIn) {
        message(tr("Grove reserved for microSD","Grove занят microSD")); return;
    }
#endif
    if (test==Test::Bus) {
        if (!Board::openBus()) return;
        char list[38]="I2C:";
        for (int i=8;i<120 && strlen(list)<34;++i)
            if (Board::present(i)) snprintf(list+strlen(list),4," %02X",i);
        Board::closeBus(); if (strlen(list)>4) message(list); return;
    }
#ifdef ARDUINO_ARCH_ESP32
#ifndef ARKOS_PLUS2_SD
    if (test==Test::GPS) {
        uart_config_t cfg{}; cfg.baud_rate=9600; cfg.data_bits=UART_DATA_8_BITS; cfg.stop_bits=UART_STOP_BITS_1;
        cfg.parity=UART_PARITY_DISABLE; cfg.flow_ctrl=UART_HW_FLOWCTRL_DISABLE; cfg.source_clk=UART_SCLK_APB;
        if (uart_is_driver_installed(UART_NUM_1) || uart_driver_install(UART_NUM_1,1024,0,0,nullptr,0)!=ESP_OK) return;
        gps=true; used=0;
        if (uart_param_config(UART_NUM_1,&cfg)!=ESP_OK || uart_set_pin(UART_NUM_1,-1,rx,-1,-1)!=ESP_OK) { stop(); return; }
        snprintf(status,sizeof status,"GPS RX %d / 9600 / RMC...",rx);
    } else if (test==Test::InfraredIn) {
        pinMode(rx,INPUT_PULLUP); edges=0; attachInterrupt(rx,pulse,FALLING); ir=true;
    } else
#endif
    if (test==Test::InfraredOut) {
        if (infrared()) snprintf(status,sizeof status,"IR TX GPIO%d / 38 kHz / 8",tx);
#if !defined(ARKOS_STICK) || defined(ARKOS_RADIO_CS)
    } else radio(test==Test::CC1101);
#else
    } else message(tr("Configure SPI pins first","Сначала настройте GPIO SPI"));
#endif
#endif
}
void poll(uint32_t now) {
#if defined(ARDUINO_ARCH_ESP32) && !defined(ARKOS_PLUS2_SD)
    if (gps) {
        char bytes[96]; int n=uart_read_bytes(UART_NUM_1,(uint8_t*)bytes,sizeof bytes,0);
        for (int i=0;i<n;++i) {
            char c=bytes[i];
            if (c=='$') used=0;
            if (c=='\n' || c=='\r') {
                sentence[used]=0;
                if (position(sentence,status,sizeof status)) { stop(); return; }
                used=0;
            } else if (used+1<sizeof sentence) sentence[used++]=c;
        }
        if (now-started>=60000) { stop(); message(tr("GPS: no fix","GPS: нет координат")); }
    }
    if (ir) {
        snprintf(status,sizeof status,"IR RX GPIO%d: %u",rx,unsigned(edges));
        if (now-started>=10000) stop();
    }
#endif
}
} }

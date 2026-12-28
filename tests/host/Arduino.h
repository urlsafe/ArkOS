#pragma once
#include <stdint.h>
#include <cstring>
#include <string>
#include <cstdio>
#include <cstdarg>
#include <ctime>
#include <algorithm>
using std::min;
using std::max;
#ifdef _WIN32
inline void gmtime_r(const time_t* t, struct tm* tmv) { gmtime_s(tmv,t); }
#endif
using String = std::string;
inline uint32_t ms = 0;
inline bool home = false;
inline auto millis() { return ms; }
inline void delay(int) {}
struct StubSerial {
    std::string input, output;
    void begin(int){}
    void printf(const char* format, ...) {
        char line[192];
        va_list args;
        va_start(args,format);
        vsnprintf(line,sizeof line,format,args);
        va_end(args);
        output=line;
    }
    void println(const char* s){output = s;}
    int available() { return input.size(); }
    int read() { int c = input.at(0); input.erase(0,1); return c; }
};
inline StubSerial Serial;
struct StubESP { unsigned getFreeHeap() { return 1024; } };
inline StubESP ESP;
inline void ledcSetup(int,int,int) {}
inline void ledcAttachPin(int,int) {}
inline void ledcWrite(int,int) {}
inline void pinMode(int,int) {}
inline long constrain(long v,long lo,long hi){return v<lo?lo:(v>hi?hi:v);}
constexpr int HIGH=1, INPUT=1, OUTPUT=2;
inline int ntpRequests = 0;
inline void configTime(int, int, const char*, const char*, const char*) { ++ntpRequests; }
inline int analogRead(int) { static int i; return (++i%2) ? 1600 : 2200; }
inline void (*queuedTask)(void*) = nullptr;
constexpr int pdPASS = 1;
inline void* taskArg=nullptr;
inline int xTaskCreate(void (*task)(void*),const char*,int,void* arg,int,void*) {
    if (queuedTask) return 0;
    queuedTask = task;
    taskArg = arg;
    return pdPASS;
}
inline void vTaskDelete(void*) { queuedTask = nullptr; }
#ifdef WITH_TOUCH
int digitalRead(int);
void digitalWrite(int,int);
inline void delayMicroseconds(int) {}
inline long map(long v,long lo,long hi,long a,long b){return a+(v-lo)*(b-a)/(hi-lo);}
#else
inline int digitalRead(int) { return home ? 0 : 1; }
inline void digitalWrite(int,int) {}
#endif
constexpr int LOW=0,INPUT_PULLUP=1;

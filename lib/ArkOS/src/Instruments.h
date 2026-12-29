#pragma once
#include <Arduino.h>
namespace Ark { namespace Instruments {
enum class Test { Bus, GPS, NRF24, CC1101, InfraredIn, InfraredOut };
bool position(char* line,char* out,size_t n);
void run(Test test);
void stop();
void poll(uint32_t now);
const char* result();
} }

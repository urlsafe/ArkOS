#pragma once
#include <Arduino.h>

namespace Ark { namespace Firmware {
const char* target();
bool dual();
bool pending();
bool confirm();
void reject();
bool begin(size_t length);
bool append(const uint8_t* data,size_t size);
bool finish(const char* digest);
void cancel();
} }

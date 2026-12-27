#pragma once
#include <Arduino.h>

namespace Ark { namespace Board {
enum class Image { Pending, Valid, Invalid, Unavailable };
bool pressed();
const char* hardwareError();
void verifyImage();
Image image();
void watch();
const char* overload();
bool openBus();
bool present(uint8_t address);
bool read(uint8_t address, uint8_t reg, uint8_t& value);
bool write(uint8_t address, uint8_t reg, uint8_t value);
void closeBus();
} }

#pragma once
#include "internal/BootBoard.h"
namespace Ark { namespace Board {
inline bool button=false, connected=false, writeOK=true;
inline const char *fault=nullptr, *load=nullptr;
inline Image integrity=Image::Valid;
inline int writes=0, opens=0, closed=0, checks=0;
inline uint8_t id=0x58;
inline bool accelerometer=false;
#ifdef ARKOS_BOOT_FIXTURE_IMPL
bool pressed() { return button; }
const char* hardwareError() { return fault; }
void verifyImage() { ++checks; }
Image image() { return integrity; }
void watch() {}
const char* overload() { return load; }
bool openBus() { ++opens; return true; }
bool present(uint8_t addr) { return (addr==0x76 && connected) || (addr==0x53 && accelerometer); }
bool read(uint8_t addr,uint8_t reg,uint8_t& val) { val=addr==0x53 && reg==0?0xe5:reg==0xd0?id:0x27; return true; }
bool write(uint8_t,uint8_t reg,uint8_t val) { ++writes; return writeOK && reg==0xf4 && val==0x27; }
void closeBus() { ++closed; }
#endif
} }

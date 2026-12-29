#pragma once
#include <ArkOS.h>

namespace Desk { namespace Wave {
#ifdef ARKOS_INSTALLER
bool enabled();
void open(int screen);
void close();
void draw();
void tick(uint32_t now);
bool event(const Ark::Event& event);
void header(const char* title);
void clockTick(uint32_t now);
void choices(const char* const* rows,int n,int index,const char* message=nullptr);
void footer(const char* message);
// Returns +1/-1 to move, 2 to select, -2 to return, 0 to ignore.
int action(const Ark::Event& event,int& pressed);
#else
inline bool enabled() { return false; }
#endif
} }

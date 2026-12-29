#pragma once
#include <ArkOS.h>
namespace Desk { namespace Tools {
void open(bool update=false);
void draw();
void tick(uint32_t now);
bool event(const Ark::Event& e);
} }

#pragma once
#include <stdint.h>

namespace Ark {
void loadLanguage();
bool setRussian(bool enabled);
bool russian();
inline const char* tr(const char* en,const char* ru) { return russian()?ru:en; }

// Printable ASCII and Russian UTF-8 share the fixed-width display grid.
namespace Text {
int columns(const char* s);
int bytes(const char* s,int cells);
bool extended(const char* s);
void draw(const char* s,int x,int y,uint16_t ink,int scale=1,bool medium=false);
}
}

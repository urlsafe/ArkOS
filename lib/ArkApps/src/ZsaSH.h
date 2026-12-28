#pragma once
#include "Package.h"

namespace Desk {
// Protection providers run on the loop task. A null provider leaves NVS writes
// atomic, and does not remove package verification or Lua limits.
struct Protection {
    virtual bool inspect()=0;
    virtual bool save(const char* key,const char* data,size_t size)=0;
    virtual bool restore(const char* key)=0;
    virtual bool erase(const char* key)=0;
    virtual ~Protection()=default;
};
namespace ZsaSH {
Protection& standard();
void use(Protection* provider);
bool inspect();
bool save(const char* key,const char* data,size_t size);
bool restore(const char* key);
bool erase(const char* key);
}
}

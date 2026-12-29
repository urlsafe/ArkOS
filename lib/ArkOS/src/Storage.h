#pragma once
#include <Preferences.h>

namespace Ark {
namespace Storage {
void probe();             // read-only until Check and SafeMod selection have finished
void start();
bool card();
bool temporary();
bool busReserved();
const char* name();
}

// The runtime selects one store per boot. A failed SD write never goes to NVS.
class Records {
    Preferences flash;
    const char* space=nullptr;
    bool readOnly=true;
public:
    bool begin(const char* ns,bool read,const char* partition);
    void end();
    size_t getBytesLength(const char* key);
    size_t getBytes(const char* key,void* dst,size_t n);
    size_t putBytes(const char* key,const void* src,size_t n);
    bool remove(const char* key);
};
}

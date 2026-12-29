#include "ZsaSH.h"
#include "Store.h"
#include <Storage.h>
#include <memory>

namespace Desk { namespace ZsaSH {
namespace {
bool shell(const char* key) { return !strcmp(key,"active"); }
const char* space(const char* key) { return shell(key)?"arkdesk":"arkapps"; }
size_t limit(const char* key) { return shell(key)?MaxFile:MaxApp; }
void previous(const char* key,char* out) { snprintf(out,16,"prev_%s",key); }
bool write(const char* key,const char* slot,const char* data,size_t size) {
    Ark::Records nv;
    if (!nv.begin(space(key),false,"desks")) return false;
    const bool ok=nv.putBytes(slot,data,size)==size;
    nv.end(); return ok;
}
bool remove(const char* key,const char* slot) {
    Ark::Records nv;
    if (!nv.begin(space(key),false,"desks")) return false;
    const bool ok=!nv.getBytesLength(slot) || nv.remove(slot);
    nv.end(); return ok;
}
enum class Read { Absent, Broken, Good, Error };
Read read(const char* key,const char* slot,char* data,size_t& size) {
    Ark::Records nv;
    if (!nv.begin(space(key),true,"desks")) return Read::Absent;
    size=nv.getBytesLength(slot);
    const bool ok=size && size<=limit(key) && nv.getBytes(slot,data,size)==size;
    nv.end();
    if (!size) return Read::Absent;
    if (!ok) return size>limit(key) || Ark::Storage::card()?Read::Broken:Read::Error;
    Profile p{};
    if (!parse(data,size,p,!shell(key))) return Read::Broken;
    bool lowMemory=false;
    if (checkSource(data,size,&lowMemory)) return Read::Good;
    return lowMemory?Read::Error:Read::Broken;
}
class Standard final : public Protection {
    bool recover(const char* key,bool force) {
        char backup[16]; previous(key,backup);
        size_t n=0;
        // Only boot or a failed foreground VM may borrow this workspace.
        Read state=Read::Absent;
        if (!force) {
            state=read(key,key,store.buffer,n);
            if (state==Read::Good) return true;
            if (state==Read::Error) return false;
        }
        Read old=read(key,backup,store.buffer,n);
        if (old!=Read::Good) {
            if (state==Read::Broken) Serial.printf("[ZsaSH] %s damaged, no valid backup. Reinstall the package.\n",key);
            return !force && old!=Read::Error;
        }
        if (!write(key,key,store.buffer,n)) return false;
        Serial.printf("[ZsaSH] restored %s\n",key);
        return remove(key,backup);
    }
public:
    bool inspect() override {
        // A missing namespace is normal on first boot. Confirm the partition
        // itself can be opened before treating absent keys as empty slots.
        Ark::Records nv;
        if (!nv.begin("arkapps",false,"desks")) return false;
        nv.end();
        if (!recover("active",false)) return false;
        for (char key[]="app0";key[3]<='5';++key[3]) if (!recover(key,false)) return false;
        return true;
    }
    bool save(const char* key,const char* data,size_t n) override {
        char backup[16]; previous(key,backup);
        std::unique_ptr<char[]> old(new(std::nothrow) char[limit(key)]);
        if (!old) return false;
        size_t size=0;
        Read state=read(key,key,old.get(),size);
        if (state==Read::Error) return false;
        if (state==Read::Good && (size!=n || memcmp(old.get(),data,n))) {
            // Commit the rollback copy first. Never sacrifice the working
            // package to make space for an update.
            if (!write(key,backup,old.get(),size)) return false;
        }
        return write(key,key,data,n);
    }
    bool restore(const char* key) override { return recover(key,true); }
    bool erase(const char* key) override {
        char backup[16]; previous(key,backup);
        return remove(key,backup) && remove(key,key);
    }
} builtin;
Protection* selected=&builtin;
}
Protection& standard() { return builtin; }
void use(Protection* provider) { selected=provider; }
bool inspect() { return !selected || selected->inspect(); }
bool save(const char* key,const char* data,size_t n) {
    if (selected) return selected->save(key,data,n);
    char backup[16]; previous(key,backup);
    return remove(key,backup) && write(key,key,data,n);
}
bool restore(const char* key) { return selected && selected->restore(key); }
bool erase(const char* key) { return (selected?selected:&builtin)->erase(key); }
} }

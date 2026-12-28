#pragma once
#include <cassert>
#include <cstring>
#include <string>
#include <map>
inline std::string savedBlob;
inline std::map<std::string,std::string> savedApps, savedUI;
inline bool flashFull=false;
struct Preferences {
    bool readOnly;
    std::string ns;
    bool begin(const char* ns,bool read,const char* partition) {
        this->ns=ns;
        assert(this->ns=="arkui" ? !partition : (this->ns=="arkdesk" || this->ns=="arkapps") && !strcmp(partition,"desks"));
        readOnly=read;
        return !read || this->ns!="arkdesk" || !savedBlob.empty();
    }
    void end() {}
    std::string& blob(const char* key) {
        if (ns=="arkui") return savedUI[key];
        if (ns=="arkapps") return savedApps[key];
        assert(!strcmp(key,"active")); return savedBlob;
    }
    bool remove(const char* key) { assert(!readOnly); return !flashFull && savedApps.erase(key); }
    size_t getBytesLength(const char* key) {return blob(key).size();}
    size_t getBytes(const char* key,void* buf,size_t n) {
        assert(readOnly && n==getBytesLength(key));
        memcpy(buf,blob(key).data(),n); return n;
    }
    size_t putBytes(const char* key,const void* buf,size_t n) {
        assert(!readOnly);
        if (flashFull) return 0;
        blob(key).assign(static_cast<const char*>(buf),n); return n;
    }
};

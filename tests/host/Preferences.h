#pragma once
#include <cassert>
#include <cstring>
#include <string>
inline std::string savedBlob;
inline bool flashFull=false;
struct Preferences {
    bool readOnly;
    bool begin(const char* ns,bool read,const char* partition) {
        assert(!strcmp(ns,"arkdesk") && !strcmp(partition,"desks"));
        readOnly=read;
        return !read || !savedBlob.empty();
    }
    void end() {}
    size_t getBytesLength(const char* key) {assert(!strcmp(key,"active")); return savedBlob.size();}
    size_t getBytes(const char* key,void* buf,size_t n) {
        assert(readOnly && n==getBytesLength(key));
        memcpy(buf,savedBlob.data(),n); return n;
    }
    size_t putBytes(const char* key,const void* buf,size_t n) {
        assert(!readOnly && !strcmp(key,"active"));
        if (flashFull) return 0;
        savedBlob.assign(static_cast<const char*>(buf),n); return n;
    }
};

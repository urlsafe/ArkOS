// Filesystem tests replace the hardware. ARK_GCM_TEST uses production HMAC.
constexpr const char* volume=".pio/host/sd-test";
bool mountCard() { return true; }
bool identify(bool) { strcpy(root,".pio/host/sd-test/device"); return true; }
#ifndef ARK_GCM_TEST
bool authenticate(const char* path,const void* data,size_t size,uint8_t* tag) {
    memset(tag,0,tagSize);
    for (size_t i=0;path[i];++i) tag[i%tagSize]^=path[i];
    for (size_t i=0;i<size;++i) tag[i%tagSize]^=static_cast<const uint8_t*>(data)[i];
    return true;
}
#endif

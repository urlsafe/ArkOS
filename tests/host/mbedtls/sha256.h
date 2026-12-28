#pragma once
#include <string>
#include <cassert>
#include <cstdint>
// Host fixture from hashlib. The virtual CYD exercises the ESP-IDF implementation.
inline std::string expectedBody, expectedDigest;
inline int mbedtls_sha256_ret(const uint8_t* data,size_t n,uint8_t* digest,int shortened) {
    assert(!shortened && expectedDigest.size()==64);
    if (expectedBody!=std::string(reinterpret_cast<const char*>(data),n)) return -1;
    for (unsigned i=0;i<32;++i) digest[i]=std::stoi(expectedDigest.substr(i*2,2),nullptr,16);
    return 0;
}
struct mbedtls_sha256_context { std::string bytes; };
inline void mbedtls_sha256_init(mbedtls_sha256_context* s) { s->bytes.clear(); }
inline int mbedtls_sha256_starts_ret(mbedtls_sha256_context*,int shortened) { return shortened; }
inline int mbedtls_sha256_update_ret(mbedtls_sha256_context* s,const uint8_t* p,size_t n) {
    s->bytes.append(reinterpret_cast<const char*>(p),n); return 0;
}
inline int mbedtls_sha256_finish_ret(mbedtls_sha256_context* s,uint8_t* digest) {
    return mbedtls_sha256_ret(reinterpret_cast<const uint8_t*>(s->bytes.data()),s->bytes.size(),digest,0);
}
inline void mbedtls_sha256_free(mbedtls_sha256_context* s) { s->bytes.clear(); }

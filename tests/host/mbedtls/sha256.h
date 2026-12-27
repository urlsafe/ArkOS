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

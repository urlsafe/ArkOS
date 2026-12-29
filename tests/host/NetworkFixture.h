#pragma once
#include <random>
// The host test uses mbedTLS with the host random source and ordinary files.
inline void esp_fill_random(void* dst, size_t n) {
    std::random_device random;
    auto* p=static_cast<unsigned char*>(dst);
    while (n--) *p++=static_cast<unsigned char>(random());
}

#pragma once
#include <array>
struct IPAddress : std::array<uint8_t, 4> {
    std::string toString() const {
        char buf[16];
        snprintf(buf,sizeof buf,"%u.%u.%u.%u",at(0),at(1),at(2),at(3));
        return buf;
    }
};

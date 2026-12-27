#pragma once
#include "Package.h"
#include <atomic>

namespace Desk {
// Only the network task touches the response and index until done is acquired.
struct Store {
    Catalog list{};
    char buffer[MaxFile+1]{};
    size_t size=0, limit=0;
    const Item* item=nullptr;
    const char* error=nullptr;
    bool shellError=false;
    std::atomic<bool> done{false};
    bool start(const Item* selected);
    bool load();
    bool install(const char* data, size_t count, const char* usbHash=nullptr);
};
} // namespace Desk

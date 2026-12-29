#pragma once
#include "Package.h"
#include <atomic>

namespace Desk {
const char* packageMessage(const char* message);
// Only the network task touches the response and index until done is acquired.
struct Store {
    Catalog list{};
    char buffer[MaxFile+1]{};
    size_t size=0, limit=0;
    const Item* item=nullptr;
    const char* error=nullptr;
    bool shellError=false, applications=false;
    std::atomic<bool> done{false};
    bool start(const Item* selected, bool apps=false);
    bool verify(const char* data, size_t count, const Profile& profile, const char* usbHash=nullptr) const;
    bool load();
    bool selected() const;
    bool install(const char* data, size_t count, const char* usbHash=nullptr);
};
// Installer and ArkStore never run at the same time. Share the 16 KiB scratch space.
extern Store store;
} // namespace Desk

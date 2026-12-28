#pragma once
#include "ZsaSH.h"

namespace Desk {
enum class Progress { Waiting, Ready, Failed };
// Supply long-lived instances at startup. Hooks run on the main loop, after
// hardware diagnostics and before the desktop. Return Waiting between steps.
struct Init {
    virtual void begin(Ark::Desktop& desktop)=0;
    virtual Progress poll(uint32_t now)=0;
    virtual ~Init()=default;
};
Ark::Desktop& startup(Ark::Desktop& desktop,Init* custom=nullptr,Protection* alternative=nullptr);
bool redirect(Ark::Feature feature);
}

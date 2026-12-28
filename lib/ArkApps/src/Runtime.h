#pragma once
#include "RunRun.h"
#include <Boot.h>

namespace Desk {
constexpr int Features=int(Ark::Feature::Count);
struct Settings {
    uint8_t version=1, headless=0, disabled=0;
    char route[Features][25]{};
    uint8_t checksum=0;
};
class Runtime final : public Ark::Desktop {
public:
    Ark::Desktop* desk=nullptr;
    Init *custom=nullptr, *init=nullptr;
    Protection* alternative=nullptr;
    Settings settings;
    const char* name() const override { return desk->name(); }
    bool check() override { return desk->check(); }
    void begin() override;
    void tick(uint32_t now) override;
    void onEvent(const Ark::Event& event) override;
private:
    enum class Stage { Starting, InitFault, GuardFault, Desktop, NoDesk, Search, Found, Missing, Dark, Maintenance };
    Stage stage=Stage::Starting;
    uint32_t since=0, heartbeat=0, beacon=0, written=0, resetAt=0;
    int guard=1, initMode=0;
    bool trial=false, linked=false, reset=false;
    char line[224]{};
    size_t used=0, expected=0, offset=0;
    bool discard=false;
    enum class Transfer { None, App, Shell, Firmware } transfer=Transfer::None;
    void enter(Stage next);
    void prepare();
    void initialize();
    void ready();
    bool configure(const Settings& next);
    bool select(const char* key,int mode);
    void serial(uint32_t now);
    void command(char* input);
    void tree();
    void abortTransfer();
    void receive(char* input);
    void standby();
};
}

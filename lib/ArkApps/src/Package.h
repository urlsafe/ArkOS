#pragma once
#include <ArkOS.h>

namespace Desk {
constexpr size_t MaxFile=16384, MaxIndex=4096, MaxItems=16;
constexpr size_t MaxApp=8192;
struct Profile { char id[25], name[17], author[25]; };
struct Item : Profile { char sha[65]; unsigned bytes; };
struct Catalog {
    Item items[MaxItems];
    unsigned count;
    const Item* find(const char* id) const;
};
extern Profile active;
bool parse(const char* data, size_t size, Profile& result, bool app=false);
bool catalog(const char* data, size_t size, Catalog& result, bool app=false);
bool matches(const Item& item, const Profile& profile, size_t size, const char* hash);

// Native views handle trusted system apps and credential entry. Lua owns Home.
Ark::Desktop& systemApps();
void openApp(int id);
void repaintSystemApp();
bool atHome();
bool atWifi();
void openInstaller();
bool startShell(const char* data, size_t size);
bool checkSource(const char* data, size_t size, bool* lowMemory=nullptr);
const char* warning();
void stopShell();
bool redraw();
bool onDesktop();
bool dispatch(const Ark::Event& e);
bool frame(uint32_t now);
bool startApplication(const char* data, size_t size);
void endApplication();
bool appEvent(const Ark::Event& event);
bool appFrame(uint32_t now);
bool appClosed();
bool appRepaint();
} // namespace Desk

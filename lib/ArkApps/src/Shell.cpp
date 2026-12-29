#include "Package.h"
#include "Launcher.h"
#include "RunRun.h"
#include "SystemUI.h"
#include "Wave.h"
#if defined(ARDUINO) && defined(ARKOS_INSTALLER) && !defined(ARKOS_STICK)
#include "../../../src/desktops/Aurora/fonts/ark_fonts.h"
#define ARK_SMOOTH_LABELS
#endif
#include <Boot.h>
#include <stdlib.h>
extern "C" {
#include <lua.h>
#include <lauxlib.h>
}

namespace Desk {
namespace {
using Ark::os;
constexpr int width=ARK_SCREEN_W, height=ARK_SCREEN_H;
constexpr size_t heapLimit=56*1024;
constexpr const char* apps[]={"apps","settings","wifi","bluetooth","speaker","mic","weather","about","installer","arkstore","notifications",nullptr};
constexpr const char* events[]={"down","tap","cancel","home","minute","wifi","ping","bluetooth",
                                "left","right","next","previous","select","weather","swipedown","swipeup"};
static_assert(sizeof events/sizeof *events==int(Ark::EventType::SwipeUp)+1,"Lua event map");
Apps::Notifications shade;
struct Machine {
    lua_State* L=nullptr;
    size_t heap=0;
    int steps=0, calls=0, pixels=0, request=-1;
    uint32_t next=0;
    bool timer=false, inApp=false, initializing=false, fileAccess=false;
    const Ark::Event* event=nullptr;
    const char* source=nullptr;
    size_t size=0;
} vm, suspended;
// Only the foreground VM runs or allocates. The paused state keeps its own heap,
// globals, event handler and timer until the app returns.
bool application=false, closing=false;
const char* violation=nullptr;

void* allocate(void*,void* p,size_t before,size_t after) {
    if (!p) before=0; // Lua passes the type tag for a new allocation.
    if (!after) { free(p); vm.heap-=before; return nullptr; }
    if (after>heapLimit-(vm.heap-before)) return nullptr;
    void* block=realloc(p,after);
    if (block) vm.heap=vm.heap-before+after;
    return block;
}
void limit(lua_State* L,lua_Debug*) {
    if (--vm.steps<=0) {
        violation=Ark::tr("Instruction limit exceeded.","Превышен лимит инструкций.");
        luaL_error(L,"instruction limit");
    }
}
int number(lua_State* L,int arg,int maxValue) {
    lua_Integer n=luaL_checkinteger(L,arg);
    if (n<0 || n>maxValue) luaL_argerror(L,arg,"out of bounds");
    return n;
}
uint16_t color(lua_State* L,int arg) {
    unsigned rgb=number(L,arg,0xffffff);
    return ((rgb>>8)&0xf800)|((rgb>>5)&0x7e0)|((rgb>>3)&31);
}
void charge(lua_State* L,int pixels) {
    if (--vm.calls<0 || (vm.pixels-=pixels)<0) {
        violation=Ark::tr("Display workload limit exceeded.","Превышен лимит отрисовки.");
        luaL_error(L,"drawing limit");
    }
}
int clear(lua_State* L) {
    charge(L,width*height);
    os.display.fillScreen(color(L,1)); return 0;
}
int rect(lua_State* L) {
    int x=number(L,1,width), y=number(L,2,height);
    int w=number(L,3,width-x), h=number(L,4,height-y);
    uint16_t c=color(L,5);
    int r=lua_isnoneornil(L,6)?0:number(L,6,min(w,h)/2);
    charge(L,w*h);
    if (w && h) {
#ifdef ARK_SMOOTH_LABELS
        if (r && !lua_isnoneornil(L,7)) os.display.fillSmoothRoundRect(x,y,w,h,r,c,color(L,7));
        else
#endif
        if (r) os.display.fillRoundRect(x,y,w,h,r,c);
        else os.display.fillRect(x,y,w,h,c);
    }
    return 0;
}
int line(lua_State* L) {
    int x=number(L,1,width-1), y=number(L,2,height-1);
    int a=number(L,3,width-1), b=number(L,4,height-1);
    charge(L,max(abs(x-a),abs(y-b))+1);
    os.display.drawLine(x,y,a,b,color(L,5)); return 0;
}
int circle(lua_State* L) {
    int x=number(L,1,width-1), y=number(L,2,height-1);
    int r=number(L,3,min(min(x,width-1-x),min(y,height-1-y)));
    charge(L,(2*r+1)*(2*r+1));
#ifdef ARK_SMOOTH_LABELS
    if (r && !lua_isnoneornil(L,5)) os.display.fillSmoothCircle(x,y,r,color(L,4),color(L,5));
    else
#endif
    os.display.fillCircle(x,y,r,color(L,4)); return 0;
}
int text(lua_State* L) {
    int x=number(L,1,width-1), y=number(L,2,height-1);
    size_t n;
    const char* s=luaL_checklstring(L,3,&n);
    uint16_t c=color(L,4);
    int scale=lua_isnoneornil(L,5)?1:number(L,5,4);
    if (!scale || n>96) return luaL_error(L,"invalid label");
    if (Ark::Text::extended(s)) {
        int cells=min(Ark::Text::columns(s),(width-x)/(6*scale));
        charge(L,cells*48*scale*scale);
        Ark::Text::draw(s,x,y,c,scale);
        return 0;
    }
    char buf[97];
    n=min(n,size_t((width-x)/(6*scale)));
    for (size_t i=0;i<n;i++) buf[i]=s[i]>=32 && s[i]<=126?s[i]:'?';
    buf[n]=0;
    charge(L,n*48*scale*scale);
    if (!n || y+8*scale>height) return 0;
    auto& d=os.display;
    d.setTextColor(c); d.setTextSize(scale);
#ifdef ARKOS_STICK
    d.drawString(buf,x,y);
#else
    if (d.fontLoaded) d.unloadFont();
    d.setTextDatum(TL_DATUM);
    d.drawString(buf,x,y,1);
#endif
    d.setTextSize(1);
    return 0;
}
#ifdef ARK_SMOOTH_LABELS
int smooth(lua_State* L) {
    int x=number(L,1,width-1), y=number(L,2,height-1);
    size_t n=0;
    const char* s=luaL_checklstring(L,3,&n);
    if (!n || n>64 || Ark::Text::columns(s)>32) return luaL_error(L,"invalid label");
    auto fg=color(L,4), bg=color(L,5);
    bool large=lua_toboolean(L,6);
    charge(L,6000+Ark::Text::columns(s)*(large?1024:196));
    if (Ark::Text::extended(s)) {
        Ark::Text::draw(s,x,y,fg,large?3:1,!large);
        return 0;
    }
    auto& d=os.display;
    const uint8_t* font=large?ark_font_sb28:ark_font_sb12;
    static const uint8_t* current=nullptr;
    if (font!=current || !d.fontLoaded) { d.loadFont(font); current=font; }
    d.setTextDatum(TL_DATUM); d.setTextColor(fg,bg);
    d.drawString(s,x,y);
    return 0;
}
#endif
int language(lua_State* L) { lua_pushstring(L,Ark::russian()?"ru":"en"); return 1; }
int info(lua_State* L) {
    static const char* const keys[]={"time","date","weather","uptime","heap","wifi","bluetooth","volume","synced","sensor","theme","widgets","brightness","language","seconds","battery",nullptr};
    char buf[64];
    switch (luaL_checkoption(L,1,nullptr,keys)) {
        case 0: os.clock.timeStr(buf,sizeof buf); break;
        case 1: os.clock.dateStr(buf,sizeof buf); break;
        case 2: os.weather.summary(buf,sizeof buf); break;
        case 3: lua_pushinteger(L,os.uptimeMs()/1000); return 1;
        case 4: lua_pushinteger(L,os.freeHeap()); return 1;
        case 5: lua_pushboolean(L,os.wifi.connected()); return 1;
        case 6: lua_pushboolean(L,os.bluetooth.enabled()); return 1;
        case 7: lua_pushinteger(L,os.audio.volume()); return 1;
        case 8: lua_pushboolean(L,os.clock.synced()); return 1;
        case 9: lua_pushstring(L,Ark::Boot::sensor()); return 1;
        case 10: lua_pushinteger(L,Apps::appearance().theme); return 1;
        case 11: lua_pushboolean(L,Apps::appearance().widgets); return 1;
        case 12: lua_pushinteger(L,Apps::appearance().brightnessPercent()); return 1;
        case 13: return language(L);
        case 14: os.clock.secondsStr(buf,sizeof buf); break;
        case 15: lua_pushinteger(L,os.battery()); return 1;
    }
    lua_pushstring(L,buf); return 1;
}
int open(lua_State* L) {
    if (vm.initializing) return luaL_error(L,"open from event or tick");
    vm.request=luaL_checkoption(L,1,nullptr,apps);
    return 0;
}
int app(lua_State* L) {
    lua_pushstring(L,launcher.name(number(L,1,Launcher::Capacity+1)-1)); return 1;
}
int launch(lua_State* L) {
    int i=number(L,1,Launcher::Capacity)-1;
    if (vm.initializing || !launcher.name(i)) return luaL_error(L,"invalid launch");
    vm.request=11+i; return 0;
}
int closeApp(lua_State* L) {
    if (vm.initializing) return luaL_error(L,"close from event or tick");
    closing=true; return 0;
}
int after(lua_State* L) {
    int ms=number(L,1,60000);
    vm.timer=ms!=0;
    vm.next=millis()+max(16,ms);
    return 0;
}
int trace(lua_State* L) {
    size_t n;
    const char* s=luaL_checklstring(L,1,&n);
    if (n>40 || strspn(s,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ._-")!=n)
        return luaL_error(L,"invalid trace");
    charge(L,width*height/2);
    Serial.printf("[ui] %s\n",s); return 0;
}
int missing(lua_State* L) {
    // Observe unavailable file APIs without ever providing a file handle.
    if (lua_type(L,2)==LUA_TSTRING) {
        const char* key=lua_tostring(L,2);
        if (!strcmp(key,"io") || !strcmp(key,"fs") || !strcmp(key,"file") || !strcmp(key,"lfs"))
            vm.fileAccess=true;
    }
    return 0;
}
int init(lua_State* L) {
    static const luaL_Reg api[]={{"clear",clear},{"rect",rect},{"line",line},{"circle",circle},
        {"text",text},{"info",info},{"language",language},{"after",after},{"trace",trace},
#ifdef ARK_SMOOTH_LABELS
        {"smooth",smooth},
#endif
        {nullptr,nullptr}};
    luaL_newlib(L,api);
    if (application) {
        lua_pushcfunction(L,closeApp); lua_setfield(L,-2,"close");
    } else {
        lua_pushcfunction(L,open); lua_setfield(L,-2,"open");
        lua_pushcfunction(L,app); lua_setfield(L,-2,"app");
        lua_pushcfunction(L,launch); lua_setfield(L,-2,"launch");
    }
    lua_pushinteger(L,width); lua_setfield(L,-2,"w");
    lua_pushinteger(L,height); lua_setfield(L,-2,"h");
    lua_pushboolean(L,width==240); lua_setfield(L,-2,"stick");
    lua_setglobal(L,"ark");
    lua_pushglobaltable(L);
    lua_newtable(L);
    lua_pushcfunction(L,missing); lua_setfield(L,-2,"__index");
    lua_setmetatable(L,-2); lua_pop(L,1);
    if (luaL_loadbufferx(L,vm.source,vm.size,application?"@app.apa":"@desktop.adesk","t")!=LUA_OK) return lua_error(L);
    lua_call(L,0,0);
    lua_getglobal(L,"event"); luaL_checktype(L,-1,LUA_TFUNCTION); lua_pop(L,1);
    lua_getglobal(L,"draw"); lua_call(L,0,0);
    return 0;
}
int paint(lua_State* L) { lua_getglobal(L,"draw"); lua_call(L,0,0); return 0; }
int handle(lua_State* L) {
    auto& e=*vm.event;
    lua_getglobal(L,"event");
    lua_pushstring(L,events[int(e.type)]);
    lua_pushinteger(L,e.x); lua_pushinteger(L,e.y);
    lua_call(L,3,0); return 0;
}
int timer(lua_State* L) { lua_getglobal(L,"tick"); lua_call(L,0,0); return 0; }
bool call(lua_CFunction entry) {
    lua_State* L=vm.L;
    if (!L) return false;
    vm.steps=120; vm.calls=512; vm.pixels=width*height*5; vm.request=-1;
    vm.fileAccess=false;
    lua_sethook(L,limit,LUA_MASKCOUNT,500);
    // Include API registration, argument construction and result handling in the protected call.
    lua_pushcfunction(L,entry);
    int result=lua_pcall(L,0,0,0);
    if (result!=LUA_OK) {
        if (result==LUA_ERRMEM) violation=Ark::tr("Lua memory exhausted.","Закончилась память Lua.");
        if (!violation && vm.fileAccess) violation=Ark::tr("File API access blocked.","Доступ к файлам запрещён.");
        const char* why=lua_type(L,-1)==LUA_TSTRING?lua_tostring(L,-1):"runtime error";
        Serial.printf("[shell] %.110s\n",why);
        stopShell(); return false;
    }
    vm.event=nullptr;
#ifdef ARKOS_INSTALLER
    if (vm.request>=11) launcher.launch(vm.request-11);
    else if (vm.request==10) shade.open();
    else if (vm.request==9) launcher.shop();
    else if (vm.request==8) openInstaller();
    else if (vm.request==0) launcher.menu();
    else if (vm.request>=2 && vm.request<=6 && redirect(Ark::Feature(vm.request-2))) return true;
    else if (vm.request>=0) {
        vm.inApp=true;
        if (Wave::enabled()) Wave::open(vm.request); else openApp(vm.request);
    }
#endif
    return true;
}
} // namespace

void stopShell() {
#ifdef ARKOS_INSTALLER
    if (vm.inApp && Wave::enabled()) Wave::close();
#endif
    if (vm.L) lua_close(vm.L);
    vm=Machine{};
}
const char* warning() { return violation; }
bool checkSource(const char* data,size_t size,bool* lowMemory) {
    // Parsing never calls the chunk or installs an API. SafeMod can still be selected.
    Machine saved=vm;
    vm=Machine{};
    vm.L=lua_newstate(allocate,nullptr);
    int result=vm.L?luaL_loadbufferx(vm.L,data,size,"@desktop.adesk","t"):LUA_ERRMEM;
    if (lowMemory) *lowMemory=result==LUA_ERRMEM;
    stopShell();
    vm=saved;
    return result==LUA_OK;
}
bool startShell(const char* data,size_t size) {
    stopShell();
    violation=nullptr;
    vm.L=lua_newstate(allocate,nullptr);
    vm.source=data; vm.size=size; vm.initializing=true;
    bool ok=call(init);
    vm.source=nullptr; vm.initializing=false;
    return ok;
}
bool redraw() { vm.inApp=false; return call(paint); }
#ifdef ARKOS_INSTALLER
bool onDesktop() { return vm.L && !vm.inApp && !application && !shade.visible(); }
#endif
bool startApplication(const char* data,size_t size) {
    suspended=vm;
    vm=Machine{};
    application=true; closing=false;
    return startShell(data,size);
}
void endApplication() {
    stopShell();
    vm=suspended; suspended=Machine{};
    application=false; closing=false; violation=nullptr;
}
bool appClosed() { return closing; }
bool appRepaint() { return call(paint); }
bool appEvent(const Ark::Event& e) { vm.event=&e; return call(handle); }
bool appFrame(uint32_t now) {
    if (vm.timer && int32_t(now-vm.next)>=0) { vm.timer=false; return call(timer); }
    return true;
}
#ifdef ARKOS_INSTALLER
bool dispatch(const Ark::Event& e) {
    if (shade.visible()) {
        if (!shade.event(e)) return true;
        if (launcher.active()) launcher.repaint();
        else if (vm.inApp) { if (Wave::enabled()) Wave::draw(); else repaintSystemApp(); }
        else return redraw();
        return true;
    }
    if (Apps::Notifications::gesture(e)) {
        const Ark::Event cancel{Ark::EventType::Cancel,e.x,e.y};
        if (launcher.active()) launcher.event(cancel);
        else if (vm.inApp) { if (Wave::enabled()) Wave::event(cancel); else systemApps().onEvent(cancel); }
        else if (!appEvent(cancel)) return false;
        if (vm.L) shade.open();
        return true;
    }
    if (launcher.active()) {
        launcher.event(e);
        if (!launcher.active() && vm.inApp && Wave::enabled()) { Wave::draw(); return true; }
        return launcher.active() || redraw();
    }
    if (vm.inApp) {
        if (Wave::enabled()) return Wave::event(e) || redraw();
        systemApps().onEvent(e);
        return !vm.L || launcher.active() || !atHome() || redraw();
    }
    if (e.type==Ark::EventType::Home) {
#ifdef ARKOS_STICK
        openInstaller(); return true;
#else
        // BOOT twice remains a way out even if the shell never opens Settings.
        static uint32_t last=0;
        const uint32_t now=millis();
        if (last && now-last<700) { last=0; openInstaller(); return true; }
        last=now;
#endif
    }
    return appEvent(e);
}
bool frame(uint32_t now) {
    if (shade.visible()) return true;
    if (launcher.active()) { launcher.tick(now); return launcher.active() || redraw(); }
    if (vm.inApp && Wave::enabled()) Wave::tick(now);
    else if (vm.inApp) systemApps().tick(now);
    else return appFrame(now);
    return true;
}
#endif
} // namespace Desk

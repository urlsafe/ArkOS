#include "Runtime.h"
#include "Launcher.h"
#include "Store.h"
#include "Updates.h"
#include <Firmware.h>
#include <Storage.h>

namespace Desk {
using namespace Ark;
namespace {
const char* const features[]={"wifi","bluetooth","speaker","mic","weather"};
static_assert(sizeof features/sizeof *features==Features,"feature names");
int feature(const char* name) {
    for (int i=0;i<Features;++i) if (!strcmp(name,features[i])) return i;
    return -1;
}
void ok(const char* message="OK") { Serial.printf("SYA:OK %s\n",message); }
void error(const char* reason) { Serial.printf("SYA:ERR %s\n",reason); }
int number(const char* s) {
    if (!*s || strlen(s)>7 || strspn(s,"0123456789")!=strlen(s)) return -1;
    return atoi(s);
}
char* argument(char* s) {
    char* space=strchr(s,' ');
    if (!space) return s+strlen(s);
    *space=0; return space+1;
}
int digit(char c) {
    if (c>='0' && c<='9') return c-'0';
    return c>='a' && c<='f'?c-'a'+10:-1;
}
void describe(const char* ns,const char* key,const char* name) {
    Records nv;
    if (!nv.begin(ns,true,"desks")) return;
    const size_t bytes=nv.getBytesLength(key);
    char backup[16]; snprintf(backup,sizeof backup,"prev_%s",key);
    const size_t previous=nv.getBytesLength(backup);
    nv.end();
    if (bytes || previous) Serial.printf("SYA:ITEM /%s/%s=%s | %u B | backup %u B\n",ns,key,name,unsigned(bytes),unsigned(previous));
}
}

void Runtime::tree() {
    Serial.printf("SYA:ITEM /system/version=%s\n",ARKOS_VERSION);
    Serial.printf("SYA:ITEM /system/storage=%s\n",Storage::name());
    Serial.printf("SYA:ITEM /system/firmware=%s %s\n",Firmware::target(),Firmware::dual()?"A/B":"single");
    Serial.printf("SYA:ITEM /system/image=%s\n",desk->name());
    Serial.printf("SYA:ITEM /system/init=%s\n",initMode==1?"custom":"RunRun");
    Serial.printf("SYA:ITEM /system/guard=%s\n",guard==2?"custom":guard?"ZsaSH":"off");
    Serial.printf("SYA:ITEM /system/desktop=%s\n",settings.headless?"off":"on");
    Serial.printf("SYA:ITEM /system/mode=%s\n",stage==Stage::Desktop?"desktop":stage==Stage::Maintenance?"maintenance":"headless");
    Serial.printf("SYA:ITEM /system/sensor=%s\n",Boot::sensor());
    for (int i=0;i<Features;++i)
        Serial.printf("SYA:ITEM /modules/%s=%s | %s\n",features[i],(settings.disabled&(1<<i))?"off":"on",
                      settings.route[i][0]?settings.route[i]:"native");
    describe("arkdesk","active",active.id[0]?active.id:"saved desktop");
    for (int i=0;i<launcher.count();++i) describe("arkapps",launcher.key(i),launcher.id(i));
    ok("tree");
}
void Runtime::standby() {
    if (stage==Stage::Maintenance) Boot::show(Boot::Screen::Found,Ark::tr("SYA! maintenance. Restart ArkOS from your PC to resume.","Обслуживание SYA! Для продолжения перезапустите ArkOS с ПК."));
    else if (stage==Stage::Dark) os.display.fillScreen(0);
}
void Runtime::abortTransfer() {
    if (transfer==Transfer::Firmware) Firmware::cancel();
    transfer=Transfer::None; offset=expected=0;
}
void Runtime::receive(char* input) {
    if (!strcmp(input,"cancel")) { abortTransfer(); ok(); return; }
    if (!strncmp(input,"data ",5)) {
        const char* hex=input+5;
        size_t n=strlen(hex);
        uint8_t bytes[96];
        if (!n || n%2 || n>sizeof bytes*2 || offset+n/2>expected) { abortTransfer(); error("Bad length"); return; }
        for (size_t i=0;i<n;i+=2) {
            int a=digit(hex[i]),b=digit(hex[i+1]);
            if (a<0 || b<0) { abortTransfer(); error("Bad hex"); return; }
            bytes[i/2]=uint8_t(a*16+b);
        }
        if (transfer==Transfer::Firmware) {
            if (!Firmware::append(bytes,n/2)) { abortTransfer(); error("OTA write failed"); return; }
        } else memcpy(store.buffer+offset,bytes,n/2);
        offset+=n/2; written=millis();
        Serial.printf("SYA:OK %u\n",unsigned(offset)); return;
    }
    if (strncmp(input,"end ",4) || strlen(input+4)!=64 || offset!=expected) {
        abortTransfer(); error("Incomplete transfer"); return;
    }
    const char* digest=input+4;
    const char* reason=nullptr;
    if (transfer==Transfer::Firmware) {
        if (!Firmware::finish(digest)) reason="Image, board or SHA-256 mismatch";
    } else {
        store.size=offset; store.buffer[offset]=0; store.item=nullptr;
        if (transfer==Transfer::App) reason=launcher.installPackage(digest);
        else {
            if (!store.install(store.buffer,store.size,digest)) reason=store.error;
            stopShell();
        }
        standby();
    }
    abortTransfer();
    if (reason) error(reason); else ok("Saved. Restart ArkOS to apply.");
}
void Runtime::command(char* input) {
    if (!strcmp(input,"hello")) {
        linked=true; heartbeat=millis();
        if (stage==Stage::Search || stage==Stage::Missing) enter(Stage::Found);
        ok("ArkOS/1 " ARKOS_VERSION); return;
    }
    if (!linked) { error("Say hello first"); return; }
    heartbeat=millis();
    if (!strcmp(input,"ping")) { ok("pong"); return; }
    if (transfer!=Transfer::None) { receive(input); return; }
    if (!strcmp(input,"tree")) { tree(); return; }
    if (!strcmp(input,"status")) {
        Serial.printf("SYA:OK ArkOS %s | %u KiB free | Wi-Fi %s | BT %s | volume %u%%\n",ARKOS_VERSION,
                      unsigned(os.freeHeap()/1024),os.wifi.connected()?"online":"offline",os.bluetooth.enabled()?"on":"off",os.audio.volume());
        return;
    }
    if (!strcmp(input,"manage")) {
        if (Updates::state()==Updates::State::Writing || Updates::state()==Updates::State::Complete) {
            error("Wi-Fi update active"); return;
        }
        if (stage==Stage::Found) { error("Wait for the black screen"); return; }
        if (stage==Stage::Desktop) {
            if (trial || launcher.active() || desk->busy()) { error("Close Apps or wait for startup/download"); return; }
            os.audio.monitor(false); stopShell(); enter(Stage::Maintenance);
        }
        ok("USB management"); return;
    }
    if (stage!=Stage::Maintenance && stage!=Stage::Dark) { error("Enter manage first"); return; }
    if (trial) { error("Waiting for OTA verification"); return; }
    if (!strcmp(input,"reboot")) { reset=true; resetAt=millis(); ok("Restarting ArkOS"); return; }
    if (!strcmp(input,"check")) {
        if (!guard) { error("Protection disabled"); return; }
        if (!ZsaSH::inspect()) { error("Storage check failed"); return; }
        launcher.scan();
        if (!desk->check()) error("Desktop needs a replacement"); else ok("Checked");
        return;
    }
    if (!strcmp(input,"beep")) { if (os.audio.beep()) ok(); else error("Speaker unavailable"); return; }
    if (!strncmp(input,"volume ",7)) {
        int v=number(input+7);
        if (v<0 || v>100) { error("Use 0..100"); return; }
        os.audio.setVolume(v); ok(); return;
    }
    if (!strncmp(input,"begin ",6)) {
        char* kind=input+6;
        int count=number(argument(kind));
        if (count<=0) { error("Invalid size"); return; }
        if (!strcmp(kind,"apa") && size_t(count)<=MaxApp) transfer=Transfer::App;
#ifdef ARKOS_INSTALLER
        else if (!strcmp(kind,"adesk") && size_t(count)<=MaxFile) transfer=Transfer::Shell;
#endif
        else if (!strcmp(kind,"firmware")) {
            if (!guard || !Firmware::begin(count)) { error("Requires protection and a second OTA slot"); return; }
            transfer=Transfer::Firmware;
        } else { error("Unsupported format or size for this image"); return; }
        offset=0; expected=count; written=millis(); ok("ready"); return;
    }
    if (!strncmp(input,"remove ",7) || !strncmp(input,"rollback ",9)) {
        bool undo=input[1]=='o'; const char* id=input+(undo?9:7);
        int index=launcher.find(id);
        const char* key=undo && !strcmp(id,"@desktop")?"active":launcher.key(index);
        if (!key || !(undo?ZsaSH::restore(key):launcher.remove(index))) { error("No such app, backup or storage unavailable"); return; }
        launcher.scan(); desk->check(); ok(); return;
    }
    if (!strncmp(input,"set ",4) || !strncmp(input,"route ",6)) {
        bool route=input[0]=='r';
        char* key=input+(route?6:4); const char* value=argument(key);
        int i=feature(key);
        int mode=!strcmp(value,"on")?1:!strcmp(value,"off")?0:-1;
        Settings next=settings;
        if (route) {
            if (i<0 || (strcmp(value,"@native") && launcher.find(value)<0)) { error("Unknown module or app"); return; }
            strcpy(next.route[i],!strcmp(value,"@native")?"":value);
        } else if (!strcmp(key,"guard") || !strcmp(key,"init")) {
            bool protection=key[0]=='g';
            if (protection && !strcmp(value,"custom") && alternative) mode=2;
            if (!protection) mode=!strcmp(value,"runrun")?0:!strcmp(value,"custom") && custom?1:-1;
            if (mode<0 || !select(key,mode)) { error("Unavailable provider or flash error"); return; }
            if (protection) {
                guard=mode; ZsaSH::use(guard==1?&ZsaSH::standard():guard==2?alternative:nullptr);
            } else initMode=mode;
            ok("Saved. Restart ArkOS to apply."); return;
        } else if (mode<0) { error("Use on or off"); return; }
        else if (!strcmp(key,"desktop")) next.headless=!mode;
        else if (i>=0) {
            if (mode) next.disabled&=~(1<<i); else next.disabled|=1<<i;
        } else { error("Unknown module"); return; }
        if (!configure(next)) error("Cannot save settings"); else ok("Saved. Restart ArkOS to apply.");
        return;
    }
    error("Unknown command");
}
void Runtime::serial(uint32_t now) {
    if (!linked && now-beacon>=1000 && !desk->busy()) {
        beacon=now; Serial.println("SYA:BEACON ArkOS/1");
    }
    if (transfer!=Transfer::None && now-written>=9000) abortTransfer();
    for (int i=0;i<256 && Serial.available();++i) {
        int c=Serial.read();
        if (c<0) break;
        if (c=='\n') {
            line[used]=0; used=0;
            if (discard) { discard=false; abortTransfer(); error("Malformed line"); continue; }
            if (!strncmp(line,"SYA:",4)) command(line+4);
            else if (stage==Stage::Desktop && !strncmp(line,"ARK:",4)) desk->serialLine(line);
        } else if (c!='\r') {
            if (c<32 || c>126 || used+1>=sizeof line) discard=true;
            else if (!discard) line[used++]=char(c);
        }
    }
}
}

#include "Launcher.h"
#include "Tools.h"
#include "Store.h"
#include "ZsaSH.h"
#include <Storage.h>
#include "Wave.h"
#ifndef ARKOS_STICK
#include "Controls.h"
#endif

namespace Desk {
using namespace Ark;
Launcher launcher;
namespace {
const char* const keys[]={"app0","app1","app2","app3","app4","app5"};
static_assert(sizeof keys/sizeof *keys==Launcher::Capacity,"one key per slot");
#ifdef ARKOS_STICK
constexpr int top=21, step=18;
#else
constexpr int top=42, step=33;
#endif
bool readSlot(Ark::Records& nv,int slot,Profile& profile) {
    const char* key=keys[slot];
    store.size=nv.getBytesLength(key);
    return store.size && store.size<=MaxApp && nv.getBytes(key,store.buffer,store.size)==store.size &&
           parse(store.buffer,store.size,profile,true);
}
}

const char* Launcher::caption(int i,bool compact) const {
    if (russian() && id(i) && !strcmp(id(i),"calculator")) return compact?"Кальк.":"Калькулятор";
    return name(i);
}
int Launcher::find(const char* id) const {
    for (int i=0;i<total;++i) if (!strcmp(id,installed[i].id)) return i;
    return -1;
}
const char* Launcher::key(int i) const { return name(i)?keys[slots[i]]:nullptr; }
bool Launcher::remove(int i) {
    if (!key(i) || !ZsaSH::erase(key(i))) return false;
    scan(); return true;
}
void Launcher::scan() {
    total=0;
    Ark::Records nv;
    if (!nv.begin("arkapps",true,"desks")) return;
    for (int i=0;i<Capacity;++i) {
        Profile p{};
        if (readSlot(nv,i,p) && find(p.id)<0) {
            slots[total]=i;
            installed[total++]=p;
        }
    }
    nv.end();
}
void Launcher::launch(int index) {
    if (!name(index)) { show(Mode::Message,Ark::tr("App unavailable","Приложение недоступно")); return; }
    Ark::Records nv;
    Profile p{};
    bool ok=nv.begin("arkapps",true,"desks") && readSlot(nv,slots[index],p) &&
            !strcmp(p.id,installed[index].id);
    nv.end();
    if (!ok) { show(Mode::Message,Ark::tr("Please reinstall this app","Переустановите приложение")); return; }
    mode=Mode::Running;
    running=index;
    result(startApplication(store.buffer,store.size));
}
void Launcher::menu() { show(Mode::Library); }
void Launcher::tools(bool update) { Tools::open(update); show(Mode::Tools); }
void Launcher::shop() {
    if (!os.wifi.connected()) { show(Mode::Message,Ark::tr("Connect in Settings > Wi-Fi","Откройте Настройки > Wi-Fi")); return; }
    since=millis();
    show(Mode::Wait,Ark::tr("Waiting for network and time...","Ожидание сети и времени..."));
}
void Launcher::fetch(const Item* item) {
    if (!store.start(item,true)) show(Mode::Message,Ark::tr("Not enough memory","Недостаточно памяти"));
    else show(Mode::Fetch,item?Ark::tr("Downloading app...","Загрузка приложения..."):Ark::tr("Loading apps...","Загрузка приложений..."));
}
void Launcher::install() {
    const char* error=installPackage();
    show(Mode::Message,error?error:Ark::tr("Installed. Open from Home.","Готово. Откройте с рабочего стола."));
}
const char* Launcher::installPackage(const char* hash) {
    Profile next{};
    if (!parse(store.buffer,store.size,next,true) || !store.verify(store.buffer,store.size,next,hash))
        return "Integrity check failed";
    int index=find(next.id);
    if (index<0 && total>=Capacity) return "Remove an app first";
    int slot=0;
    if (index>=0) slot=slots[index];
    else while (slot<total && slots[slot]==slot) ++slot;
    bool valid=startApplication(store.buffer,store.size);
    endApplication();
    if (!valid) return "App failed its startup check";
    bool saved=ZsaSH::save(keys[slot],store.buffer,store.size);
    if (saved) scan();
    return saved?nullptr:Storage::card()?"Cannot save to microSD":Storage::temporary()?"Session memory full":"Cannot save to flash";
}
void Launcher::result(bool success) {
    if (success && !appClosed()) return;
    endApplication();
    if (!success && key(running) && ZsaSH::restore(key(running))) {
        scan(); show(Mode::Message,Ark::tr("Previous app restored","Возвращена предыдущая версия")); return;
    }
    show(success?Mode::Closed:Mode::Message,success?nullptr:Ark::tr("Application stopped","Приложение остановлено"));
}
void Launcher::tick(uint32_t now) {
    if (mode==Mode::Tools) { Tools::tick(now); return; }
#ifdef ARKOS_INSTALLER
    if (Wave::enabled() && mode!=Mode::Running && mode!=Mode::Trust) Wave::clockTick(now);
#endif
    if (mode==Mode::Running) result(appFrame(now));
    else if (mode==Mode::Wait) {
        if (!os.wifi.connected() || now-since>40000) show(Mode::Message,Ark::tr("Check Wi-Fi and NTP","Проверьте Wi-Fi и NTP"));
        else if (os.clock.synced() && os.weather.state()!=WeatherState::Loading) fetch(nullptr);
    } else if (mode==Mode::Fetch && store.done.load()) {
        if (store.error) show(Mode::Message,store.error);
        else if (store.item) install();
        else show(Mode::Catalog);
    }
}
void Launcher::show(Mode next,const char* message) {
    mode=next; status=packageMessage(message); focus=first=0; pressed=-1;
    if (active()) repaint();
}
int Launcher::entries() const {
    return mode==Mode::Library ? 1+total : int(store.list.count);
}
int Launcher::rows() const {
    if (mode==Mode::Library || mode==Mode::Catalog) return min(3,entries()-first)+(entries()>3)+1;
    if (mode==Mode::Details) return 3;
    if (mode==Mode::Remove || mode==Mode::Trust) return 2;
    return mode==Mode::Fetch?0:1;
}
const char* Launcher::title() const {
    if (mode==Mode::Library) return Ark::tr("Apps","Приложения");
    if (mode==Mode::Details || mode==Mode::Remove) return caption(selected);
    return "ArkStore";
}
const char* Launcher::row(int i) const {
    if (mode==Mode::Trust) return i?Ark::tr("I trust this code. Install","Доверяю коду. Установить"):Ark::tr("Cancel","Отмена");
    if (mode==Mode::Details) return i==0?Ark::tr("Open","Открыть"):i==1?Ark::tr("Remove...","Удалить..."):Ark::tr("Back","Назад");
    if (mode==Mode::Remove) return i==0?Ark::tr("Keep app","Оставить приложение"):Ark::tr("Confirm removal","Подтвердить удаление");
    if (i==rows()-1) return Ark::tr("Home","Главная");
    if (i==min(3,entries()-first)) return Ark::tr("Next page  >","Далее  >");
    int n=first+i;
    if (mode==Mode::Library) return n?caption(n-1):"ArkStore";
    if (russian() && !strcmp(store.list.items[n].id,"calculator")) return "Калькулятор";
    return store.list.items[n].name;
}
void Launcher::repaint() {
    pressed=-1;
    if (mode==Mode::Tools) { Tools::draw(); return; }
    if (mode==Mode::Running) { result(appRepaint()); return; }
#ifdef ARKOS_INSTALLER
    if (Wave::enabled() && mode!=Mode::Trust) {
        const char* items[5];
        for (int i=0;i<rows();++i) items[i]=row(i);
        Wave::header(title()); Wave::choices(items,rows(),focus,status); return;
    }
#endif
    auto& d=os.display;
#ifdef ARKOS_STICK
    d.fillScreen(0x0884); d.setTextSize(1); d.setTextColor(0xffff);
    Text::draw(title(),5,6,0xffff);
    if (status) Text::draw(status,8,67,0xffff);
    Text::draw(tr("B: move   A: select   Hold A: home","B: далее  A: выбор  Долго A: домой"),5,120,0xffff);
#else
    d.fillScreen(Apps::Background);
    Apps::header(title());
    if (status) Apps::label(status,160,133,Apps::Mint);
    Apps::label(mode==Mode::Catalog?Ark::tr("Tap an app to install or update","Выберите приложение для установки"):"ArkPackageApps  /  .apa",160,222,Apps::Muted);
#endif
    if (mode==Mode::Trust) {
        const auto& item=store.list.items[selected];
        const int y=top+2*step+5;
        Text::draw(tr("Install only trusted code!","Только доверенный код!"),10,y,0xfdac);
        Text::draw(tr("Apps see input while open.","Приложение видит ваш ввод."),10,y+12,0xffff);
        Text::draw(item.name,10,y+24,0xffff);
        Text::draw(item.author,10,y+36,0xadd9);
        char digest[34]; snprintf(digest,sizeof digest,"SHA-256: %.20s...",item.sha);
        Text::draw(digest,10,y+48,0xadd9);
    }
    for (int i=0;i<rows();++i) {
        int y=top+step*i;
        const char* action="";
        if (mode==Mode::Catalog && i<min(3,entries()-first))
            action=find(store.list.items[first+i].id)<0?Ark::tr("Install","Установить"):Ark::tr("Update","Обновить");
#ifdef ARKOS_STICK
        d.fillRoundRect(5,y,230,16,3,i==focus?0x47d9:0x19ca);
        auto ink=i==focus?0x0884:0xffff;
        Text::draw(row(i),12,y+4,ink); Text::draw(action,172,y+4,ink);
#else
        d.fillRoundRect(10,y,300,step-3,6,Apps::Card);
        Apps::label(row(i),22,y+15,Apps::White,Apps::Card,ML_DATUM);
        Apps::label(action,254,y+15,Apps::Mint,Apps::Card);
#endif
    }
}
void Launcher::choose(int i) {
    if (mode==Mode::Trust) {
        if (i==1) fetch(&store.list.items[selected]); else show(Mode::Catalog);
    } else if (mode==Mode::Details) {
        if (i==0) launch(selected);
        else if (i==1) show(Mode::Remove);
        else menu();
    } else if (mode==Mode::Remove) {
        if (i==0) { menu(); return; }
        if (remove(selected)) menu();
        else show(Mode::Message,Ark::tr("Cannot remove app","Ошибка удаления"));
    } else if (i==rows()-1) show(Mode::Closed);
    else if (i==min(3,entries()-first)) {
        first=first+3<entries()?first+3:0; focus=0; repaint();
    } else if (mode==Mode::Catalog) { selected=first+i; show(Mode::Trust); }
    else if (first+i==0) shop();
    else { selected=first+i-1; show(Mode::Details); }
}
void Launcher::event(const Event& e) {
    if (mode==Mode::Tools) { if (!Tools::event(e)) show(Mode::Closed); return; }
    // Keep the shared scratch buffer reserved until the HTTPS task finishes.
    if (mode==Mode::Fetch) return;
    if (e.type==EventType::Home) {
        if (mode==Mode::Running) endApplication();
        show(Mode::Closed); return;
    }
    if (mode==Mode::Running) { result(appEvent(e)); return; }
#ifdef ARKOS_INSTALLER
    if (Wave::enabled() && mode!=Mode::Trust) {
        int a=Wave::action(e,pressed);
        if (a==-2) show(Mode::Closed);
        else if (a==2) choose(focus);
        else if (a) { focus=(focus+rows()+a)%rows(); repaint(); }
        return;
    }
#endif
    if (e.type==EventType::Next || e.type==EventType::Previous) {
        focus=(focus+rows()+(e.type==EventType::Next?1:-1))%rows(); repaint();
    } else if (e.type==EventType::Select) choose(focus);
    else if (e.type==EventType::Down || e.type==EventType::Tap) {
        int hit=e.y<39 && e.x>=276 ? -2 : e.y>=top ? (e.y-top)/step : -1;
        if (e.type==EventType::Down) { pressed=hit; return; }
        int old=pressed; pressed=-1;
        if (old!=hit) return;
        if (hit==-2) show(Mode::Closed);
        else if (hit>=0 && hit<rows()) choose(hit);
    } else if (e.type==EventType::Cancel || e.type==EventType::SwipeDown || e.type==EventType::SwipeUp ||
               e.type==EventType::SwipeLeft || e.type==EventType::SwipeRight) pressed=-1;
}
} // namespace Desk

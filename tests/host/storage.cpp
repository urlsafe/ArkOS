#include <Storage.h>
#include <filesystem>
#include <fstream>
using namespace Ark;
namespace fs=std::filesystem;
int main() {
    fs::path dir=".pio/host/sd-test/device";
    fs::remove_all(dir);
    savedApps["app0"]="old"; savedBlob="desk"; savedUI["lang"]="1";
    Storage::probe(); assert(!Storage::card() && !fs::exists(dir));
    assert(Storage::temporary());
    Records demo;
    assert(demo.begin("arkapps",false,"desks") && !demo.getBytesLength("app0"));
    assert(demo.putBytes("app0","demo",4)==4 && savedApps["app0"]=="old");
    assert(demo.remove("app0") && !demo.getBytesLength("app0"));
    std::string data(16384,'x');
    assert(demo.putBytes("app0",data.data(),16384)==16384);
    assert(demo.putBytes("app1",data.data(),8192)==8192);
    assert(!demo.putBytes("app1",data.data(),8193) && demo.getBytesLength("app1")==8192);
    assert(!demo.putBytes("app2","x",1) && !demo.putBytes("app0",data.data(),16385));
    assert(demo.remove("app0") && demo.remove("app1")); demo.end();
    Storage::start(); assert(Storage::card() && Storage::busReserved());
    Records store;
    char buf[4]{};
    assert(store.begin("arkapps",false,"desks"));
    assert(store.getBytes("app0",buf,3)==3 && !strcmp(buf,"old"));
    assert(!store.putBytes("../bad","no",2));
    assert(store.putBytes("app0","new",3)==3 && savedApps["app0"]=="old");
    fs::path file=dir/"arkapps/app0.bin";
    fs::rename(file,file.string()+".bak");
    assert(store.getBytes("app0",buf,3)==3 && !strcmp(buf,"new"));
    assert(store.putBytes("app0","now",3)==3);
    fs::create_directory(file.string()+".tmp");
    assert(!store.putBytes("app0","bad",3));
    assert(store.getBytes("app0",buf,3)==3 && !strcmp(buf,"now"));
    fs::remove(file.string()+".tmp");
    fs::copy_file(file,dir/"arkapps/app1.bin");
    assert(!store.getBytes("app1",buf,3));
    std::fstream(file,std::ios::in|std::ios::out|std::ios::binary).seekp(33).put('z');
    assert(!store.getBytes("app0",buf,3) && !buf[0]);
    assert(store.remove("app0"));
    Storage::start(); assert(!store.getBytesLength("app0")); // no resurrection on reboot
    store.end(); assert(store.begin("arkdesk",true,"desks"));
    assert(store.getBytes("active",buf,4)==4 && !memcmp(buf,"desk",4));
    assert(!store.putBytes("active","x",1)); store.end();
    assert(store.begin("arkui",false,nullptr));
    fs::remove_all(dir);
    assert(!store.putBytes("lang","0",1) && savedUI["lang"]=="1");
    store.end();
    Storage::probe(); Storage::start(); // different blank card, same device
    assert(Storage::card() && store.begin("arkdesk",true,"desks"));
    assert(!store.getBytesLength("active") && !fs::exists(dir/"arkui/lang.bin"));
    store.end(); fs::remove_all(dir);
    puts("PASS: removable storage import, recovery, tamper, removal and no fallback during writes");
}

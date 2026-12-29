#include <Storage.h>
#include <internal/SavedNetworks.h>
#include <filesystem>
#include <fstream>
using namespace Ark;
using namespace Ark::SavedNetworks;
namespace fs=std::filesystem;
int main() {
    fs::path root=".pio/host/sd-test/device";
    fs::remove_all(root);
    for (auto path:{".pio/host/wifi0.enc",".pio/host/wifi1.enc"}) fs::remove(path);
    char ssid[33]{},pass[65]{};
    assert(!load(0,ssid,pass));
    assert(save("demo1","first-password") && save("demo2","other-password") && save("demo3","newest-password"));
    assert(load(0,ssid,pass) && !strcmp(pass,"newest-password"));
    Storage::probe();
    assert(Storage::temporary() && !load(0,ssid,pass) && !save("temp","not-stored"));
    Storage::start();
    assert(Storage::card() && load(0,ssid,pass) && !strcmp(pass,"newest-password"));
    assert(savedUI["sdnet"].size()==1 && save("demo4","fourth-password"));
    assert(load(3,ssid,pass) && !strcmp(ssid,"demo1") && !load(4,ssid,pass));
    assert(save("demo4","new-password") && load(0,ssid,pass) && !strcmp(pass,"new-password"));
    assert(load(1,ssid,pass) && !strcmp(ssid,"demo3"));
    for (auto& file:fs::directory_iterator(root/"network")) {
        std::ifstream stream(file.path(),std::ios::binary);
        std::string raw((std::istreambuf_iterator<char>(stream)),{});
        assert(raw.find("password")==std::string::npos && raw.find("demo")==std::string::npos);
    }
    // Write a damaged ciphertext through Records so the outer integrity tag
    // remains valid. Only the GCM authentication failure rejects this record.
    Records sd;
    assert(sd.begin("network",false,nullptr));
    for (auto key:{"wifi1","wifi0"}) {
        std::string bytes(sd.getBytesLength(key),'\0');
        assert(!bytes.empty() && sd.getBytes(key,bytes.data(),bytes.size())==bytes.size());
        bytes.back()^=1;
        assert(sd.putBytes(key,bytes.data(),bytes.size())==bytes.size());
        if (!strcmp(key,"wifi1")) assert(load(0,ssid,pass) && !strcmp(pass,"fourth-password"));
    }
    sd.end(); assert(!load(0,ssid,pass));
    fs::remove_all(root); Storage::probe(); Storage::start();
    assert(!load(0,ssid,pass)); // Blank replacement card must not import SPIFFS again.
    assert(save("guest","") && load(0,ssid,pass) && !*pass);
    assert(clear() && !load(0,ssid,pass) && savedUI["netkey"].empty());
    assert(fs::is_empty(root/"network") && !fs::exists(".pio/host/wifi1.enc"));
    fs::remove_all(root);
    puts("PASS: mbedTLS AES-GCM, migration, four Wi-Fi slots, previous generation, corruption, card replacement and forget");
}

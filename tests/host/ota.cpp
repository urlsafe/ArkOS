#include <Firmware.h>
#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>

extern "C" bool verifyRollbackLater();
int main() {
    using namespace Ark::Firmware;
    ota::single=true;
    assert(!dual() && !begin(16));
    ota::single=false;
    assert(dual() && verifyRollbackLater() && !begin(0) && !begin(1025));
    expectedDigest=std::string(64,'b');
    ota::beginOk=false;
    assert(!begin(64) && !ota::open && !ota::selected);
    ota::beginOk=true;
    assert(begin(1));
    const uint8_t bytes[]={0xe9,0};
    assert(!append(bytes,sizeof bytes) && ota::bytes.empty() && !ota::selected);
    cancel();
    assert(!ota::open && !ota::selected);
    assert(begin(64));
    ota::writeOk=false;
    assert(!append(bytes,1) && ota::bytes.empty() && !ota::selected);
    cancel();
    assert(!ota::open && !ota::selected);
    ota::writeOk=true;
    auto feed=[](const std::string& data) {
        assert(begin(data.size()) && !begin(20));
        expectedBody=data;
        for (unsigned char c:data) assert(append(&c,1));
        assert(ota::bytes==data && !ota::selected);
    };
    const auto image=std::string("\xe9\0\x01",3)+target()+"payload";
    feed("wrong board"); assert(!finish(expectedDigest.c_str()));
    feed(image); assert(!finish(std::string(64,'1').c_str()));
    feed(image); cancel(); assert(!ota::open && !ota::selected);
    assert(begin(64) && !finish(expectedDigest.c_str()) && !ota::open);
    ota::valid=false; feed(image); assert(!finish(expectedDigest.c_str()) && !ota::open && !ota::selected);
    ota::valid=true; ota::selectOk=false;
    feed(image); assert(!finish(expectedDigest.c_str()) && !ota::open && !ota::selected);
    ota::selectOk=true;
    feed(image); assert(finish(expectedDigest.c_str()) && ota::selected);
    ota::state=ESP_OTA_IMG_PENDING_VERIFY; assert(pending() && !begin(64));
    reject(); assert(ota::state==ESP_OTA_IMG_INVALID);
    ota::state=ESP_OTA_IMG_PENDING_VERIFY; assert(confirm() && !pending());
    puts("PASS: OTA target split across chunks, size, single writer, cancellation, begin/write/select failures, digest, image rejection, trial rollback and confirmation (fake ESP-IDF)");
}

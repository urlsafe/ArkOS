#include <ArkOS.h>
#include "Storage.h"
#include <esp_timer.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

namespace {

// Days since 1970-01-01 from a civil date (Howard Hinnant's algorithm)
int64_t daysFromCivil(int y, int m, int d) {
    y -= (m <= 2);
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = (unsigned)(y - era * 400);
    const unsigned doy = (153u * (unsigned)(m + (m > 2 ? -3 : 9)) + 2u) / 5u + (unsigned)d - 1u;
    const unsigned doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
    return era * 146097LL + (int64_t)doe - 719468LL;
}

int monthFromName(const char* m) {
    static const char* names[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    for (int i = 0; i < 12; i++) {
        if (strncmp(m, names[i], 3) == 0) return i + 1;
    }
    return 1;
}

}  // namespace

namespace Ark {

void Clock::begin() {
    char mon[8] = {0};
    int day = 1, year = 2026;
    sscanf(__DATE__, "%3s %d %d", mon, &day, &year);
    int hour = 0, minute = 0, second = 0;
    sscanf(__TIME__, "%d:%d:%d", &hour, &minute, &second);

    const int month = monthFromName(mon);
    const int64_t days = daysFromCivil(year, month, day);
    _baseEpoch = (uint32_t)(days * 86400LL + hour * 3600 + minute * 60 + second);
    Records nv;
    uint32_t t=0;
    if (nv.begin("arkui",true,nullptr)) {
        if (nv.getBytesLength("local")==4) nv.getBytes("local",&t,4);
        nv.end();
    }
    _manual=t>=1704067200 && t<=2145916799;
    _localBase=t;
}

bool Clock::setLocal(uint32_t t) {
    if (t && (t<1704067200 || t>2145916799)) return false;
    Records nv;
    if (!nv.begin("arkui",false,nullptr)) return false;
    bool ok=nv.putBytes("local",&t,4)==4;
    nv.end();
    if (ok) { _localBase=t-uint32_t(esp_timer_get_time()/1000000LL); _manual=t!=0; }
    return ok;
}

uint32_t Clock::now() const {
    if (_manual) return _localBase+uint32_t(esp_timer_get_time()/1000000LL);
    const time_t utc = time(nullptr);
    if (utc >= 1704067200) return static_cast<uint32_t>(utc);
    return _baseEpoch + (uint32_t)(esp_timer_get_time() / 1000000LL);
}

bool Clock::synced() const { return time(nullptr) >= 1704067200; }

void Clock::timeStr(char* buf, size_t n) const {
    time_t t = (time_t)now() + offsetSeconds();
    struct tm tmv;
    gmtime_r(&t, &tmv);
    snprintf(buf, n, "%02d:%02d", tmv.tm_hour, tmv.tm_min);
}

void Clock::secondsStr(char* buf,size_t n) const {
    time_t t=(time_t)now()+offsetSeconds();
    struct tm tmv{};
    gmtime_r(&t,&tmv);
    snprintf(buf,n,"%02d:%02d:%02d",tmv.tm_hour,tmv.tm_min,tmv.tm_sec);
}

void Clock::dateStr(char* buf, size_t n) const {
    static const char* wdays[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    static const char* months[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                     "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    time_t t = (time_t)now() + offsetSeconds();
    struct tm tmv;
    gmtime_r(&t, &tmv);
    static const char* const daysRu[]={"Вс","Пн","Вт","Ср","Чт","Пт","Сб"};
    static const char* const monthsRu[]={"янв","фев","мар","апр","май","июн","июл","авг","сен","окт","ноя","дек"};
    snprintf(buf, n, "%s, %d %s", (russian()?daysRu:wdays)[tmv.tm_wday % 7], tmv.tm_mday,
             (russian()?monthsRu:months)[tmv.tm_mon % 12]);
}

}  // namespace Ark

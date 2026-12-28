#include "ArkOS.h"
#include <cJSON.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <atomic>
#include <cmath>

namespace {
// One producer, one consumer. Never touch the desktop from a network callback.
struct Forecast {
    uint32_t generation;
    bool ok;
    int code, offset;
    float temperature;
};
Forecast result{};
std::atomic<bool> complete{false};
bool busy = false;
struct Response {
    char data[2048];
    size_t size;
    bool overflow;
};

esp_err_t receive(esp_http_client_event_t* event) {
    if (event->event_id != HTTP_EVENT_ON_DATA) return ESP_OK;
    auto& body = *static_cast<Response*>(event->user_data);
    if (body.overflow || size_t(event->data_len) >= sizeof body.data - body.size) {
        body.overflow = true;
        return ESP_FAIL;
    }
    memcpy(body.data + body.size, event->data, event->data_len);
    body.size += event->data_len;
    return ESP_OK;
}

cJSON* get(const char* url) {
    Response body{};
    esp_http_client_config_t cfg{};
    cfg.url = url;
    cfg.user_agent = "ArkOS/" ARKOS_VERSION;
    cfg.crt_bundle_attach = esp_crt_bundle_attach;
    cfg.disable_auto_redirect = true;
    cfg.timeout_ms = 7500;
    cfg.event_handler = receive;
    cfg.user_data = &body;
    auto client = esp_http_client_init(&cfg);
    if (!client) return nullptr;
    bool ok = esp_http_client_perform(client) == ESP_OK && esp_http_client_get_status_code(client) == 200;
    esp_http_client_cleanup(client);
    return ok && !body.overflow ? cJSON_ParseWithOpts(body.data, nullptr, true) : nullptr;
}

bool coordinate(cJSON* json, const char* key, double& value, int limit) {
    auto item = cJSON_GetObjectItemCaseSensitive(json, key);
    if (cJSON_IsNumber(item)) value = item->valuedouble;
    else if (cJSON_IsString(item)) {
        char* end;
        value = strtod(item->valuestring, &end);
        if (end == item->valuestring || *end) return false;
    } else return false;
    return std::isfinite(value) && fabs(value) <= limit;
}

bool fetch(Forecast& out) {
#if defined(ARKOS_LATITUDE) && defined(ARKOS_LONGITUDE)
    const double lat = ARKOS_LATITUDE, lon = ARKOS_LONGITUDE;
    if (fabs(lat) > 90 || fabs(lon) > 180) return false;
#else
    double lat, lon;
    auto geo = get("https://get.geojs.io/v1/ip/geo.json");
    if (!geo) return false;
    bool located = coordinate(geo, "latitude", lat, 90) && coordinate(geo, "longitude", lon, 180);
    cJSON_Delete(geo);
    if (!located) return false;
#endif
    char url[180];
    snprintf(url, sizeof url, "https://api.open-meteo.com/v1/forecast?latitude=%.2f&longitude=%.2f"
             "&current=temperature_2m,weather_code&timezone=auto", lat, lon);
    auto weather = get(url);
    if (!weather) return false;
    auto current = cJSON_GetObjectItemCaseSensitive(weather, "current");
    auto temp = cJSON_GetObjectItemCaseSensitive(current, "temperature_2m");
    auto code = cJSON_GetObjectItemCaseSensitive(current, "weather_code");
    auto offset = cJSON_GetObjectItemCaseSensitive(weather, "utc_offset_seconds");
    const bool ok = cJSON_IsNumber(temp) && fabs(temp->valuedouble) <= 100 &&
        cJSON_IsNumber(code) && code->valueint >= 0 && code->valueint <= 99 &&
        cJSON_IsNumber(offset) && fabs(offset->valuedouble) <= 14 * 3600;
    if (ok) {
        out.code = code->valueint;
        out.temperature = temp->valuedouble;
        out.offset = offset->valueint;
    }
    cJSON_Delete(weather);
    return ok;
}

void worker(void*) {
    result.ok = fetch(result);
    complete.store(true);
    vTaskDelete(nullptr);
}
} // namespace

namespace Ark {
bool Weather::refresh() {
    if (!_online || busy || !os.enabled(Feature::Weather)) return false;
    _request = true;
    return true;
}

bool Weather::poll(uint32_t now, bool online) {
    const auto previous = _state;
    if (online != _online) {
        ++_generation;
        _online = online;
        _since = now;
        _request = false;
        _state = online ? WeatherState::Syncing : WeatherState::Offline;
        if (online) configTime(0, 0, "pool.ntp.org", "time.cloudflare.com", "time.google.com");
    }
    if (busy && complete.exchange(false)) {
        busy = false;
        if (_generation == result.generation) {
            _since = now;
            _state = result.ok ? WeatherState::Current : WeatherState::Failed;
            if (result.ok) {
                os.clock._offset = result.offset;
                _code = result.code;
                _temperature = result.temperature;
                _valid = true;
            }
        }
    }
    if (!os.enabled(Feature::Weather)) _state=WeatherState::Offline;
    if (!online || busy || !os.enabled(Feature::Weather)) return previous != _state;
    const bool ready = os.clock.synced();
    if (_request || (_state == WeatherState::Current && now - _since >= 1800000) ||
        (_state == WeatherState::Failed && now - _since >= 60000)) {
        _state = WeatherState::Syncing;
        _since = now;
        _request = false;
    }
    if (_state == WeatherState::Syncing) {
        if (ready) {
            result = {};
            result.generation = _generation;
            busy = xTaskCreate(worker, "weather", 12288, nullptr, 1, nullptr) == pdPASS;
            _state = busy ? WeatherState::Loading : WeatherState::Failed;
            _since = now;
        } else if (now - _since >= 20000) {
            _state = WeatherState::Failed;
            _since = now;
        }
    }
    return previous != _state;
}

const char* Weather::status() const {
    switch (_state) {
        case WeatherState::Syncing: return "Syncing time...";
        case WeatherState::Loading: return "Updating weather...";
        case WeatherState::Current: return "Current conditions";
        case WeatherState::Failed: return os.clock.synced() ? "Weather unavailable" : "Waiting for NTP";
        default: return "Connect to Wi-Fi";
    }
}

const char* Weather::conditions() const {
    if (!_valid) return "No data";
    if (_code == 0) return "Clear";
    if (_code <= 2) return "Partly cloudy";
    if (_code == 3) return "Overcast";
    if (_code <= 48) return "Fog";
    if (_code <= 57) return "Drizzle";
    if (_code <= 67) return "Rain";
    if (_code <= 77 || _code == 85 || _code == 86) return "Snow";
    return _code < 95 ? "Showers" : "Thunderstorm";
}

void Weather::summary(char* text, size_t size) const {
    if (!_valid) snprintf(text, size, "%s", status());
    else snprintf(text, size, "%s%.1f C  %s", _state == WeatherState::Current ? "" : "Last: ",
                  _temperature, conditions());
}
} // namespace Ark

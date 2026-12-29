#include "ArkOS.h"
#ifdef ARKOS_BUTTON_BOARD
namespace Ark {
const char* Audio::inputName() const { return tr("Unavailable","Недоступно"); }
const char* Audio::outputName() const { return inputName(); }
void Audio::setVolume(int) {}
bool Audio::beep(uint16_t,uint16_t) { return false; }
bool Audio::monitor(bool) { return false; }
void Audio::poll(uint32_t) {}
}
#else
#ifdef ARKOS_STICK
#include <M5Unified.h>
#elif defined(ARKOS_S3_16MB)
#include <driver/i2s.h>
#else
#include <driver/dac_common.h>
#endif

namespace {
#ifdef ARKOS_STICK
int16_t samples[320]; // Owned by M5.Mic until isRecording() becomes zero.
#elif defined(ARKOS_S3_16MB)
constexpr int MicPin = 1;
uint32_t phase, step;
bool startI2s() {
    i2s_config_t cfg{};
    cfg.mode = i2s_mode_t(I2S_MODE_MASTER | I2S_MODE_TX);
    cfg.sample_rate = 16000;
    cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    cfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    cfg.dma_buf_count = 4;
    cfg.dma_buf_len = 128;
    cfg.tx_desc_auto_clear = true;
    if (i2s_driver_install(I2S_NUM_0, &cfg, 0, nullptr) != ESP_OK) return false;
    i2s_pin_config_t pins{};
    pins.mck_io_num = pins.data_in_num = I2S_PIN_NO_CHANGE;
    pins.bck_io_num = 16;
    pins.ws_io_num = 17;
    pins.data_out_num = 18;
    if (i2s_set_pin(I2S_NUM_0, &pins) == ESP_OK) return true;
    i2s_driver_uninstall(I2S_NUM_0);
    return false;
}

void pump(int volume) {
    // One non-blocking DMA submission per tick. Duplicate mono into both slots.
    int16_t block[256];
    for (unsigned i = 0; i < 128; ++i) {
        const uint32_t p = (phase + i * step) >> 16;
        const int triangle = (p < 32768 ? p : 65535 - p) - 16384;
        block[2*i] = block[2*i+1] = triangle * volume / 100;
    }
    size_t bytes = 0;
    i2s_write(I2S_NUM_0, block, sizeof block, &bytes, 0);
    phase += step * (bytes / 4);
}
#else
constexpr int MicPin = 35;
#endif

void silence() {
#ifdef ARKOS_STICK
    M5.Speaker.stop();
    M5.Speaker.end();
#elif defined(ARKOS_S3_16MB)
    i2s_driver_uninstall(I2S_NUM_0);
#else
#ifdef ARKOS_E32R28T
    digitalWrite(4, HIGH);
#endif
    dac_cw_generator_disable();
    dac_output_disable(DAC_CHANNEL_2);
#endif
}
} // namespace

namespace Ark {
const char* Audio::inputName() const {
#ifdef ARKOS_CARDPUTER
    return "Cardputer PDM";
#elif defined(ARKOS_PLUS2) || defined(ARKOS_STICK_PLUS)
    return Ark::tr("Built-in PDM","Встроенный PDM");
#elif defined(ARKOS_STICKS3)
    return Ark::tr("Built-in ES8311","Встроенный ES8311");
#elif defined(ARKOS_S3_16MB)
    return Ark::tr("External ADC / GPIO1","Внешний АЦП / GPIO1");
#else
    return Ark::tr("External ADC / GPIO35","Внешний АЦП / GPIO35");
#endif
}

const char* Audio::outputName() const {
#ifdef ARKOS_CARDPUTER
    return "Cardputer I2S";
#elif defined(ARKOS_PLUS2) || defined(ARKOS_STICK_PLUS)
    return Ark::tr("Built-in buzzer","Встроенный зуммер");
#elif defined(ARKOS_STICKS3)
    return Ark::tr("ES8311 speaker","Динамик ES8311");
#elif defined(ARKOS_S3_16MB)
    return "I2S / MAX98357A";
#else
    return "DAC2 / GPIO26";
#endif
}

void Audio::setVolume(int percent) {
    _volume = constrain(percent, 0, 100);
    if (!_volume && _playing) { silence(); _playing = false; }
}

bool Audio::beep(uint16_t hz, uint16_t durationMs) {
    if (!os.enabled(Feature::Speaker)) return false;
    if (_listening || !_volume || !durationMs || durationMs > 5000 || hz < 150 || hz > 5000) return false;
    if (_playing) { silence(); _playing = false; }
#ifdef ARKOS_STICK
    if (!M5.Speaker.begin()) return false;
    // Cap the hardware gain below 75% on battery-powered StickS3.
    M5.Speaker.setVolume(_volume * 190 / 100);
    if (!M5.Speaker.tone(hz, durationMs)) { silence(); return false; }
#elif defined(ARKOS_S3_16MB)
    if (!startI2s()) return false;
    step = (uint64_t(hz) << 32) / 16000;
    phase = 0;
    // Queue the first 32 ms before the desktop repaints the speaker controls.
    for (int i=0; i<4; ++i) pump(_volume);
#else
    // Use only DAC2. GPIO25 (DAC1) is the touch clock on CYD.
    const auto gain = _volume <= 25 ? DAC_CW_SCALE_8 : _volume <= 50 ? DAC_CW_SCALE_4 :
                      _volume <= 75 ? DAC_CW_SCALE_2 : DAC_CW_SCALE_1;
    dac_cw_config_t cfg{DAC_CHANNEL_2, gain, DAC_CW_PHASE_0, hz, 0};
    if (dac_output_enable(DAC_CHANNEL_2) != ESP_OK || dac_cw_generator_config(&cfg) != ESP_OK ||
        dac_cw_generator_enable() != ESP_OK) { silence(); return false; }
#ifdef ARKOS_E32R28T
    pinMode(4, OUTPUT);
    digitalWrite(4, LOW);
#endif
#endif
    _playing = true;
    _end = millis() + durationMs;
    return true;
}

bool Audio::monitor(bool enable) {
    if (enable && !os.enabled(Feature::Mic)) return false;
    if (_listening == enable) return true;
    if (_playing) { silence(); _playing = false; }
    _level = 0;
#ifdef ARKOS_STICK
    if (enable) {
        M5.Speaker.end();
        if (!M5.Mic.record(samples, 320, 16000)) { M5.Mic.end(); return false; }
    } else {
        M5.Mic.end();
        memset(samples, 0, sizeof samples);
    }
#else
    if (enable) pinMode(MicPin, INPUT);
#endif
    _sampleAt = millis();
    _listening = enable;
    return true;
}

void Audio::poll(uint32_t now) {
    if (_playing) {
        if (int32_t(now - _end) >= 0) { silence(); _playing = false; }
#ifdef ARKOS_S3_16MB
        else pump(_volume);
#endif
    }
    if (!_listening || now - _sampleAt < 24) return;
    _sampleAt = now;
    int lo = 32767, hi = -32768;
#ifdef ARKOS_STICK
    if (M5.Mic.isRecording()) return;
    for (int s : samples) { lo = min(lo, s); hi = max(hi, s); }
    if (!M5.Mic.record(samples, 320, 16000)) { monitor(false); return; }
    const int level = (hi - lo) / 120;
#else
    for (int i = 0; i < 32; ++i) {
        const int s = analogRead(MicPin);
        lo = min(lo, s); hi = max(hi, s);
    }
    const int level = (hi - lo) / 12;
#endif
    _level = max(int(_level) * 3 / 4, min(100, level));
}
} // namespace Ark
#endif

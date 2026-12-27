#pragma once
enum {DAC_CHANNEL_2, DAC_CW_SCALE_8, DAC_CW_SCALE_4, DAC_CW_SCALE_2, DAC_CW_SCALE_1, DAC_CW_PHASE_0};
constexpr int ESP_OK=0;
struct dac_cw_config_t { int channel, scale, phase, frequency, offset; };
inline bool sounding = false;
inline int dac_output_enable(int) {return ESP_OK;}
inline void dac_output_disable(int) {}
inline int dac_cw_generator_config(dac_cw_config_t*) {return ESP_OK;}
inline int dac_cw_generator_enable() {sounding = true; return ESP_OK;}
inline void dac_cw_generator_disable() {sounding = false;}

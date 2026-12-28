#pragma once
#include <cassert>
#include <vector>
using i2s_mode_t = int;
#include <esp_err.h>
enum { I2S_MODE_MASTER=1, I2S_MODE_TX=2, I2S_BITS_PER_SAMPLE_16BIT=16,
       I2S_CHANNEL_FMT_RIGHT_LEFT=4, I2S_COMM_FORMAT_STAND_I2S=8, I2S_PIN_NO_CHANGE=-1, I2S_NUM_0=0 };
struct i2s_config_t {
    int mode, sample_rate, bits_per_sample, channel_format, communication_format, dma_buf_count, dma_buf_len;
    bool tx_desc_auto_clear;
};
struct i2s_pin_config_t { int mck_io_num, data_in_num, bck_io_num, ws_io_num, data_out_num; };
inline bool i2sActive=false, i2sPinsOk=true, i2sFull=false;
inline std::vector<int16_t> pcm;
inline int i2s_driver_install(int port,i2s_config_t* c,int,void*) {
    assert(!i2sActive && !port && c->mode==(I2S_MODE_MASTER|I2S_MODE_TX));
    assert(c->sample_rate==16000 && c->bits_per_sample==16 && c->channel_format==I2S_CHANNEL_FMT_RIGHT_LEFT);
    assert(c->dma_buf_count==4 && c->dma_buf_len==128 && c->tx_desc_auto_clear);
    i2sActive=true;
    pcm.clear();
    return ESP_OK;
}
inline int i2s_set_pin(int port,i2s_pin_config_t* p) {
    assert(!port && i2sActive && p->bck_io_num==16 && p->ws_io_num==17 && p->data_out_num==18);
    assert(p->mck_io_num==-1 && p->data_in_num==-1);
    return i2sPinsOk ? ESP_OK : -1;
}
inline void i2s_driver_uninstall(int port) {assert(i2sActive && !port); i2sActive=false;}
inline void i2s_write(int port, int16_t* block, size_t size, size_t* written, int wait) {
    assert(i2sActive && !port && !wait && size==512);
    *written = i2sFull ? 0 : size;
    for (size_t i=0; i<*written/2; i+=2) {
        assert(block[i]==block[i+1]);
        pcm.push_back(block[i]);
    }
}

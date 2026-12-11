#include "stopwatch_mic.h"

#include "aap_mic.h"
#include "bsp/m5stack_stopwatch.h"
#include "driver/i2s_std.h"
#include "esp_codec_dev_defaults.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *const tag = "stopwatch_mic";
static i2s_chan_handle_t rx;
static const audio_codec_ctrl_if_t *control;
static const audio_codec_if_t *codec;
static bool audio_rail_may_be_on, rx_enabled, power_fault;

void stopwatch_mic_stop() {
    if (rx_enabled) i2s_channel_disable(rx);
    rx_enabled = false;
    if (codec) audio_codec_delete_codec_if(codec);
    codec = nullptr;
    if (control) audio_codec_delete_ctrl_if(control);
    control = nullptr;
    if (rx) i2s_del_channel(rx);
    rx = nullptr;
    if (audio_rail_may_be_on) {
        power_fault = bsp_feature_enable(BSP_FEATURE_MIC, false) != ESP_OK;
        if (power_fault) ESP_LOGE(tag, "Audio rail shutdown failed; capture disabled for this boot");
    }
    audio_rail_may_be_on = false;
}

static bool start_capture() {
    if (power_fault || bsp_feature_enable(BSP_FEATURE_SPEAKER, false) != ESP_OK) return false;

    i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(static_cast<i2s_port_t>(CONFIG_BSP_I2S_NUM), I2S_ROLE_MASTER);
    chan.dma_desc_num = 3;
    chan.dma_frame_num = stopwatch_mic_read_bytes / sizeof(int16_t);
    if (i2s_new_channel(&chan, nullptr, &rx) != ESP_OK) return false;

    const i2s_std_config_t io = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(aap_mic::sample_rate),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = {
            .mclk = BSP_I2S_MCLK, .bclk = BSP_I2S_SCLK, .ws = BSP_I2S_LCLK,
            .dout = GPIO_NUM_NC, .din = BSP_I2S_DSIN, .invert_flags = {},
        },
    };
    if (i2s_channel_init_std_mode(rx, &io) != ESP_OK) return false;
    audio_rail_may_be_on = true;
    if (bsp_feature_enable(BSP_FEATURE_MIC, true) != ESP_OK) return false;
    vTaskDelay(pdMS_TO_TICKS(10));

    audio_codec_i2c_cfg_t bus = {
        .port = BSP_I2C_NUM, .addr = ES8311_CODEC_DEFAULT_ADDR, .bus_handle = bsp_i2c_get_handle(),
    };
    control = audio_codec_new_i2c_ctrl(&bus);
    if (!control) return false;
    es8311_codec_cfg_t config = {};
    config.ctrl_if = control;
    config.codec_mode = ESP_CODEC_DEV_WORK_MODE_ADC;
    config.pa_pin = GPIO_NUM_NC;
    config.use_mclk = true;
    codec = es8311_codec_new(&config);
    if (!codec) return false;

    esp_codec_dev_sample_info_t format = {};
    format.sample_rate = aap_mic::sample_rate;
    format.bits_per_sample = 16;
    format.channel = 1;
    if (codec->set_fs(codec, &format) != ESP_CODEC_DEV_OK ||
        codec->set_mic_gain(codec, 30) != ESP_CODEC_DEV_OK ||
        codec->enable(codec, true) != ESP_CODEC_DEV_OK) return false;
    return true;
}

bool stopwatch_mic_prepare() {
    if (start_capture()) return true;
    stopwatch_mic_stop();
    return false;
}

bool stopwatch_mic_enable() {
    rx_enabled = i2s_channel_enable(rx) == ESP_OK;
    return rx_enabled;
}

bool stopwatch_mic_read(uint8_t *pcm) {
    size_t bytes = 0;
    return i2s_channel_read(rx, pcm, stopwatch_mic_read_bytes, &bytes, 40) == ESP_OK &&
           bytes == stopwatch_mic_read_bytes;
}

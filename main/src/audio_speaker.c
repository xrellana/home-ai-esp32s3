#include "audio_speaker.h"

#include <stdbool.h>
#include <string.h>

#include "app_config.h"
#include "board_pins.h"
#include "driver/i2s_std.h"
#include "esp_log.h"
#include "wav.h"

static const char *TAG = "audio_speaker";

static i2s_chan_handle_t s_tx_chan;
static uint32_t s_sample_rate_hz;

esp_err_t audio_speaker_init(uint32_t sample_rate_hz)
{
    if (s_tx_chan != NULL) {
        return audio_speaker_set_sample_rate(sample_rate_hz);
    }

    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_1, I2S_ROLE_MASTER);
    esp_err_t err = i2s_new_channel(&chan_cfg, &s_tx_chan, NULL);
    if (err != ESP_OK) {
        return err;
    }

    i2s_std_slot_config_t slot_cfg =
        I2S_STD_MSB_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO);
    slot_cfg.slot_mask = I2S_STD_SLOT_LEFT;

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(sample_rate_hz),
        .slot_cfg = slot_cfg,
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = BOARD_SPK_GPIO_BCLK,
            .ws = BOARD_SPK_GPIO_WS,
            .dout = BOARD_SPK_GPIO_DOUT,
            .din = I2S_GPIO_UNUSED,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false,
            },
        },
    };

    err = i2s_channel_init_std_mode(s_tx_chan, &std_cfg);
    if (err != ESP_OK) {
        return err;
    }

    err = i2s_channel_enable(s_tx_chan);
    if (err == ESP_OK) {
        s_sample_rate_hz = sample_rate_hz;
        ESP_LOGI(TAG, "MAX98357A ready: DIN=%d BCLK=%d LRC=%d rate=%lu",
                 BOARD_SPK_GPIO_DOUT, BOARD_SPK_GPIO_BCLK, BOARD_SPK_GPIO_WS,
                 (unsigned long)s_sample_rate_hz);
    }
    return err;
}

esp_err_t audio_speaker_set_sample_rate(uint32_t sample_rate_hz)
{
    if (s_tx_chan == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    if (s_sample_rate_hz == sample_rate_hz) {
        return ESP_OK;
    }

    i2s_std_clk_config_t clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(sample_rate_hz);
    esp_err_t err = i2s_channel_disable(s_tx_chan);
    if (err != ESP_OK) {
        return err;
    }

    err = i2s_channel_reconfig_std_clock(s_tx_chan, &clk_cfg);
    if (err != ESP_OK) {
        return err;
    }

    err = i2s_channel_enable(s_tx_chan);
    if (err == ESP_OK) {
        s_sample_rate_hz = sample_rate_hz;
    }
    return err;
}

esp_err_t audio_speaker_write_pcm16(const int16_t *samples, size_t sample_count)
{
    if (s_tx_chan == NULL || samples == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    const uint8_t *cursor = (const uint8_t *)samples;
    size_t remaining = sample_count * sizeof(int16_t);

    while (remaining > 0) {
        size_t bytes_written = 0;
        esp_err_t err = i2s_channel_write(s_tx_chan, cursor, remaining, &bytes_written, 1000);
        if (err != ESP_OK) {
            return err;
        }
        if (bytes_written == 0) {
            return ESP_ERR_TIMEOUT;
        }
        cursor += bytes_written;
        remaining -= bytes_written;
    }

    return ESP_OK;
}

esp_err_t audio_speaker_play_wav(const uint8_t *wav_data, size_t wav_size)
{
    wav_info_t info = {0};
    esp_err_t err = wav_parse(wav_data, wav_size, &info);
    if (err != ESP_OK) {
        return err;
    }
    if (info.channels != HOME_AI_TTS_CHANNELS || info.bits_per_sample != HOME_AI_TTS_BITS_PER_SAMPLE) {
        ESP_LOGE(TAG, "Unsupported WAV: channels=%u bits=%u",
                 info.channels, info.bits_per_sample);
        return ESP_ERR_NOT_SUPPORTED;
    }

    err = audio_speaker_set_sample_rate(info.sample_rate_hz);
    if (err != ESP_OK) {
        return err;
    }

    ESP_LOGI(TAG, "Playing WAV: %u Hz, %u bytes",
             (unsigned int)info.sample_rate_hz, (unsigned int)info.data_size);
    return audio_speaker_write_pcm16((const int16_t *)info.data, info.data_size / sizeof(int16_t));
}

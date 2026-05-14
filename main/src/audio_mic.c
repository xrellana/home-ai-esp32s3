#include "audio_mic.h"

#include <stdbool.h>
#include <string.h>

#include "app_config.h"
#include "board_pins.h"
#include "driver/i2s_std.h"
#include "esp_log.h"

static const char *TAG = "audio_mic";

static i2s_chan_handle_t s_rx_chan;

static int16_t clamp_i16(int32_t value)
{
    if (value > INT16_MAX) {
        return INT16_MAX;
    }
    if (value < INT16_MIN) {
        return INT16_MIN;
    }
    return (int16_t)value;
}

esp_err_t audio_mic_init(void)
{
    if (s_rx_chan != NULL) {
        return ESP_OK;
    }

    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    esp_err_t err = i2s_new_channel(&chan_cfg, NULL, &s_rx_chan);
    if (err != ESP_OK) {
        return err;
    }

    i2s_std_slot_config_t slot_cfg =
        I2S_STD_MSB_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO);
    slot_cfg.slot_mask = I2S_STD_SLOT_LEFT;

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(HOME_AI_MIC_SAMPLE_RATE_HZ),
        .slot_cfg = slot_cfg,
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = BOARD_MIC_GPIO_BCLK,
            .ws = BOARD_MIC_GPIO_WS,
            .dout = I2S_GPIO_UNUSED,
            .din = BOARD_MIC_GPIO_DIN,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false,
            },
        },
    };

    err = i2s_channel_init_std_mode(s_rx_chan, &std_cfg);
    if (err != ESP_OK) {
        return err;
    }

    err = i2s_channel_enable(s_rx_chan);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "INMP441 ready: DIN=%d BCLK=%d WS=%d",
                 BOARD_MIC_GPIO_DIN, BOARD_MIC_GPIO_BCLK, BOARD_MIC_GPIO_WS);
    }
    return err;
}

esp_err_t audio_mic_read_pcm16(int16_t *samples,
                               size_t sample_count,
                               size_t *samples_read,
                               uint32_t timeout_ms)
{
    if (s_rx_chan == NULL || samples == NULL || samples_read == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    *samples_read = 0;
    int32_t raw[128];

    while (*samples_read < sample_count) {
        size_t remaining = sample_count - *samples_read;
        size_t want = remaining < 128 ? remaining : 128;
        size_t bytes_read = 0;

        esp_err_t err = i2s_channel_read(
            s_rx_chan, raw, want * sizeof(raw[0]), &bytes_read, timeout_ms);
        if (err != ESP_OK) {
            return err;
        }

        size_t got = bytes_read / sizeof(raw[0]);
        if (got == 0) {
            break;
        }

        for (size_t i = 0; i < got; ++i) {
            // INMP441 is 24-bit data in a 32-bit slot. This shift leaves headroom.
            samples[*samples_read + i] = clamp_i16(raw[i] >> 14);
        }
        *samples_read += got;
    }

    return ESP_OK;
}

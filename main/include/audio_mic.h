#pragma once

#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

esp_err_t audio_mic_init(void);
esp_err_t audio_mic_read_pcm16(int16_t *samples,
                               size_t sample_count,
                               size_t *samples_read,
                               uint32_t timeout_ms);

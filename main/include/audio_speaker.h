#pragma once

#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

esp_err_t audio_speaker_init(uint32_t sample_rate_hz);
esp_err_t audio_speaker_set_sample_rate(uint32_t sample_rate_hz);
esp_err_t audio_speaker_write_pcm16(const int16_t *samples, size_t sample_count);
esp_err_t audio_speaker_play_wav(const uint8_t *wav_data, size_t wav_size);

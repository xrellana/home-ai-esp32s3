#pragma once

#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#define WAV_HEADER_SIZE 44

typedef struct {
    uint16_t channels;
    uint32_t sample_rate_hz;
    uint16_t bits_per_sample;
    const uint8_t *data;
    size_t data_size;
} wav_info_t;

esp_err_t wav_create_from_pcm16(const int16_t *samples,
                                size_t sample_count,
                                uint32_t sample_rate_hz,
                                uint16_t channels,
                                uint8_t **out_wav,
                                size_t *out_wav_size);

esp_err_t wav_parse(const uint8_t *wav_data, size_t wav_size, wav_info_t *out_info);

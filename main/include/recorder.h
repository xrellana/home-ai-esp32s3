#pragma once

#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

typedef struct {
    int16_t *samples;
    size_t sample_count;
    uint32_t sample_rate_hz;
} recorder_audio_t;

esp_err_t recorder_record_utterance(recorder_audio_t *out_audio);
void recorder_free_audio(recorder_audio_t *audio);

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

typedef struct {
    uint8_t *audio_wav;
    size_t audio_wav_size;
} ai_http_response_t;

esp_err_t ai_http_client_post_conversation(const uint8_t *request_wav,
                                           size_t request_wav_size,
                                           uint32_t sample_rate_hz,
                                           ai_http_response_t *out_response);

void ai_http_client_free_response(ai_http_response_t *response);

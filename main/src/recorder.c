#include "recorder.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "app_config.h"
#include "audio_mic.h"
#include "esp_heap_caps.h"
#include "esp_log.h"

static const char *TAG = "recorder";

static uint32_t average_abs_energy(const int16_t *samples, size_t sample_count)
{
    uint64_t sum = 0;
    for (size_t i = 0; i < sample_count; ++i) {
        int32_t v = samples[i];
        sum += (uint32_t)(v < 0 ? -v : v);
    }
    return sample_count == 0 ? 0 : (uint32_t)(sum / sample_count);
}

esp_err_t recorder_record_utterance(recorder_audio_t *out_audio)
{
    if (out_audio == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    memset(out_audio, 0, sizeof(*out_audio));

    const size_t max_samples =
        HOME_AI_MIC_SAMPLE_RATE_HZ * (size_t)CONFIG_HOME_AI_RECORD_MAX_SECONDS;
    const size_t chunk_samples =
        HOME_AI_MIC_SAMPLE_RATE_HZ * HOME_AI_RECORDER_CHUNK_MS / 1000U;

    int16_t *buffer = heap_caps_malloc(max_samples * sizeof(int16_t),
                                       MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (buffer == NULL) {
        buffer = heap_caps_malloc(max_samples * sizeof(int16_t), MALLOC_CAP_8BIT);
    }
    if (buffer == NULL) {
        return ESP_ERR_NO_MEM;
    }

    size_t total_samples = 0;
    size_t silence_ms = 0;
    bool heard_speech = false;

    ESP_LOGI(TAG, "Recording up to %d seconds", CONFIG_HOME_AI_RECORD_MAX_SECONDS);

    while (total_samples + chunk_samples <= max_samples) {
        size_t got = 0;
        esp_err_t err = audio_mic_read_pcm16(
            buffer + total_samples, chunk_samples, &got, 1000);
        if (err != ESP_OK) {
            free(buffer);
            return err;
        }
        if (got == 0) {
            continue;
        }

        uint32_t energy = average_abs_energy(buffer + total_samples, got);
        total_samples += got;

        if (energy >= CONFIG_HOME_AI_VAD_ENERGY_THRESHOLD) {
            heard_speech = true;
            silence_ms = 0;
        } else if (heard_speech) {
            silence_ms += HOME_AI_RECORDER_CHUNK_MS;
        }

        uint32_t recorded_ms = (uint32_t)(total_samples * 1000U / HOME_AI_MIC_SAMPLE_RATE_HZ);
        if (heard_speech &&
            recorded_ms >= CONFIG_HOME_AI_RECORD_MIN_MS &&
            silence_ms >= CONFIG_HOME_AI_RECORD_END_SILENCE_MS) {
            break;
        }
    }

    out_audio->samples = buffer;
    out_audio->sample_count = total_samples;
    out_audio->sample_rate_hz = HOME_AI_MIC_SAMPLE_RATE_HZ;

    ESP_LOGI(TAG, "Recorded %u samples (%u ms)",
             (unsigned int)total_samples,
             (unsigned int)(total_samples * 1000U / HOME_AI_MIC_SAMPLE_RATE_HZ));
    return ESP_OK;
}

void recorder_free_audio(recorder_audio_t *audio)
{
    if (audio == NULL) {
        return;
    }
    free(audio->samples);
    memset(audio, 0, sizeof(*audio));
}

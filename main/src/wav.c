#include "wav.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "esp_heap_caps.h"

static void put_le16(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)(value & 0xff);
    p[1] = (uint8_t)((value >> 8) & 0xff);
}

static void put_le32(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)(value & 0xff);
    p[1] = (uint8_t)((value >> 8) & 0xff);
    p[2] = (uint8_t)((value >> 16) & 0xff);
    p[3] = (uint8_t)((value >> 24) & 0xff);
}

static uint16_t get_le16(const uint8_t *p)
{
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t get_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

esp_err_t wav_create_from_pcm16(const int16_t *samples,
                                size_t sample_count,
                                uint32_t sample_rate_hz,
                                uint16_t channels,
                                uint8_t **out_wav,
                                size_t *out_wav_size)
{
    if (samples == NULL || out_wav == NULL || out_wav_size == NULL || channels == 0) {
        return ESP_ERR_INVALID_ARG;
    }

    size_t data_size = sample_count * sizeof(int16_t);
    size_t wav_size = WAV_HEADER_SIZE + data_size;
    uint8_t *wav = heap_caps_malloc(wav_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (wav == NULL) {
        wav = heap_caps_malloc(wav_size, MALLOC_CAP_8BIT);
    }
    if (wav == NULL) {
        return ESP_ERR_NO_MEM;
    }

    memcpy(wav + 0, "RIFF", 4);
    put_le32(wav + 4, (uint32_t)(wav_size - 8));
    memcpy(wav + 8, "WAVE", 4);
    memcpy(wav + 12, "fmt ", 4);
    put_le32(wav + 16, 16);
    put_le16(wav + 20, 1);
    put_le16(wav + 22, channels);
    put_le32(wav + 24, sample_rate_hz);
    put_le32(wav + 28, sample_rate_hz * channels * sizeof(int16_t));
    put_le16(wav + 32, channels * sizeof(int16_t));
    put_le16(wav + 34, 16);
    memcpy(wav + 36, "data", 4);
    put_le32(wav + 40, (uint32_t)data_size);
    memcpy(wav + WAV_HEADER_SIZE, samples, data_size);

    *out_wav = wav;
    *out_wav_size = wav_size;
    return ESP_OK;
}

esp_err_t wav_parse(const uint8_t *wav_data, size_t wav_size, wav_info_t *out_info)
{
    if (wav_data == NULL || out_info == NULL || wav_size < WAV_HEADER_SIZE) {
        return ESP_ERR_INVALID_ARG;
    }
    if (memcmp(wav_data + 0, "RIFF", 4) != 0 || memcmp(wav_data + 8, "WAVE", 4) != 0) {
        return ESP_ERR_INVALID_RESPONSE;
    }

    size_t offset = 12;
    bool found_fmt = false;
    bool found_data = false;
    wav_info_t info = {0};

    while (offset + 8 <= wav_size) {
        const uint8_t *chunk = wav_data + offset;
        uint32_t chunk_size = get_le32(chunk + 4);
        size_t chunk_data_offset = offset + 8;
        size_t next_offset = chunk_data_offset + chunk_size + (chunk_size & 1U);

        if (chunk_data_offset + chunk_size > wav_size) {
            return ESP_ERR_INVALID_SIZE;
        }

        if (memcmp(chunk, "fmt ", 4) == 0) {
            if (chunk_size < 16 || get_le16(wav_data + chunk_data_offset) != 1) {
                return ESP_ERR_NOT_SUPPORTED;
            }
            info.channels = get_le16(wav_data + chunk_data_offset + 2);
            info.sample_rate_hz = get_le32(wav_data + chunk_data_offset + 4);
            info.bits_per_sample = get_le16(wav_data + chunk_data_offset + 14);
            found_fmt = true;
        } else if (memcmp(chunk, "data", 4) == 0) {
            info.data = wav_data + chunk_data_offset;
            info.data_size = chunk_size;
            found_data = true;
        }

        if (found_fmt && found_data) {
            *out_info = info;
            return ESP_OK;
        }
        offset = next_offset;
    }

    return ESP_ERR_NOT_FOUND;
}

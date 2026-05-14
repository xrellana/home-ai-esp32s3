#include "ai_http_client.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app_config.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "sdkconfig.h"

static const char *TAG = "ai_http";

static const char *BOUNDARY = "----home-ai-esp32s3-boundary";

static uint8_t *alloc_audio_response(size_t size)
{
    uint8_t *p = heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (p == NULL) {
        p = heap_caps_malloc(size, MALLOC_CAP_8BIT);
    }
    return p;
}

static esp_err_t http_write_all(esp_http_client_handle_t client,
                                const void *data,
                                size_t data_size)
{
    const char *cursor = (const char *)data;
    size_t remaining = data_size;

    while (remaining > 0) {
        size_t chunk = remaining > INT_MAX ? INT_MAX : remaining;
        int written = esp_http_client_write(client, cursor, (int)chunk);
        if (written < 0) {
            return ESP_FAIL;
        }
        if (written == 0) {
            return ESP_ERR_TIMEOUT;
        }
        cursor += written;
        remaining -= (size_t)written;
    }

    return ESP_OK;
}

esp_err_t ai_http_client_post_conversation(const uint8_t *request_wav,
                                           size_t request_wav_size,
                                           uint32_t sample_rate_hz,
                                           ai_http_response_t *out_response)
{
    if (request_wav == NULL || request_wav_size == 0 || out_response == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    memset(out_response, 0, sizeof(*out_response));

    char preamble[768];
    int preamble_len = snprintf(
        preamble,
        sizeof(preamble),
        "--%s\r\n"
        "Content-Disposition: form-data; name=\"device_id\"\r\n\r\n"
        "%s\r\n"
        "--%s\r\n"
        "Content-Disposition: form-data; name=\"sample_rate\"\r\n\r\n"
        "%lu\r\n"
        "--%s\r\n"
        "Content-Disposition: form-data; name=\"language\"\r\n\r\n"
        "zh-CN\r\n"
        "--%s\r\n"
        "Content-Disposition: form-data; name=\"audio\"; filename=\"recording.wav\"\r\n"
        "Content-Type: audio/wav\r\n\r\n",
        BOUNDARY,
        CONFIG_HOME_AI_DEVICE_ID,
        BOUNDARY,
        (unsigned long)sample_rate_hz,
        BOUNDARY,
        BOUNDARY);

    char epilogue[96];
    int epilogue_len = snprintf(epilogue, sizeof(epilogue), "\r\n--%s--\r\n", BOUNDARY);

    if (preamble_len <= 0 || preamble_len >= (int)sizeof(preamble) ||
        epilogue_len <= 0 || epilogue_len >= (int)sizeof(epilogue)) {
        return ESP_ERR_INVALID_SIZE;
    }

    int64_t write_len = (int64_t)preamble_len + (int64_t)request_wav_size + (int64_t)epilogue_len;
    if (write_len <= 0 || write_len > INT32_MAX) {
        return ESP_ERR_INVALID_SIZE;
    }

    esp_http_client_config_t config = {
        .url = CONFIG_HOME_AI_SERVER_URL,
        .timeout_ms = 60000,
        .buffer_size = 4096,
        .buffer_size_tx = 4096,
    };

    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == NULL) {
        return ESP_ERR_NO_MEM;
    }

    char content_type[96];
    snprintf(content_type, sizeof(content_type), "multipart/form-data; boundary=%s", BOUNDARY);

    esp_http_client_set_method(client, HTTP_METHOD_POST);
    esp_http_client_set_header(client, "Content-Type", content_type);
    esp_http_client_set_header(client, "Accept", "audio/wav");

    esp_err_t err = esp_http_client_open(client, (int)write_len);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "HTTP open failed: %s", esp_err_to_name(err));
        esp_http_client_cleanup(client);
        return err;
    }

    err = http_write_all(client, preamble, (size_t)preamble_len);
    if (err != ESP_OK) {
        goto cleanup;
    }
    err = http_write_all(client, request_wav, request_wav_size);
    if (err != ESP_OK) {
        goto cleanup;
    }
    err = http_write_all(client, epilogue, (size_t)epilogue_len);
    if (err != ESP_OK) {
        goto cleanup;
    }

    int content_length = esp_http_client_fetch_headers(client);
    int status_code = esp_http_client_get_status_code(client);
    if (status_code != 200) {
        ESP_LOGE(TAG, "Server returned HTTP %d", status_code);
        err = ESP_FAIL;
        goto cleanup;
    }
    if (content_length <= 0 || content_length > (int)HOME_AI_MAX_RESPONSE_AUDIO_BYTES) {
        ESP_LOGE(TAG, "Bad response length: %d", content_length);
        err = ESP_ERR_INVALID_SIZE;
        goto cleanup;
    }

    uint8_t *response = alloc_audio_response((size_t)content_length);
    if (response == NULL) {
        err = ESP_ERR_NO_MEM;
        goto cleanup;
    }

    int total_read = 0;
    while (total_read < content_length) {
        int n = esp_http_client_read(
            client, (char *)response + total_read, content_length - total_read);
        if (n < 0) {
            free(response);
            err = ESP_FAIL;
            goto cleanup;
        }
        if (n == 0) {
            break;
        }
        total_read += n;
    }

    if (total_read != content_length) {
        free(response);
        err = ESP_ERR_INVALID_SIZE;
        goto cleanup;
    }

    out_response->audio_wav = response;
    out_response->audio_wav_size = (size_t)total_read;
    ESP_LOGI(TAG, "Received %d bytes of audio", total_read);
    err = ESP_OK;

cleanup:
    esp_http_client_close(client);
    esp_http_client_cleanup(client);
    return err;
}

void ai_http_client_free_response(ai_http_response_t *response)
{
    if (response == NULL) {
        return;
    }
    free(response->audio_wav);
    memset(response, 0, sizeof(*response));
}

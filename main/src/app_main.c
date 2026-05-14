#include <stdbool.h>
#include <stdlib.h>

#include "ai_http_client.h"
#include "app_config.h"
#include "audio_mic.h"
#include "audio_speaker.h"
#include "esp_err.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "recorder.h"
#include "wake_detector.h"
#include "wav.h"
#include "wifi_manager.h"

static const char *TAG = "home_ai";

static esp_err_t init_nvs(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    return err;
}

static void run_one_conversation_turn(void)
{
    recorder_audio_t recording = {0};
    uint8_t *request_wav = NULL;
    size_t request_wav_size = 0;
    ai_http_response_t response = {0};

    esp_err_t err = recorder_record_utterance(&recording);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Record failed: %s", esp_err_to_name(err));
        goto done;
    }

    err = wav_create_from_pcm16(recording.samples,
                                recording.sample_count,
                                recording.sample_rate_hz,
                                HOME_AI_MIC_CHANNELS,
                                &request_wav,
                                &request_wav_size);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "WAV encode failed: %s", esp_err_to_name(err));
        goto done;
    }

    err = ai_http_client_post_conversation(
        request_wav, request_wav_size, recording.sample_rate_hz, &response);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Conversation request failed: %s", esp_err_to_name(err));
        goto done;
    }

    err = audio_speaker_play_wav(response.audio_wav, response.audio_wav_size);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Playback failed: %s", esp_err_to_name(err));
        goto done;
    }

done:
    recorder_free_audio(&recording);
    free(request_wav);
    ai_http_client_free_response(&response);
}

void app_main(void)
{
    ESP_ERROR_CHECK(init_nvs());
    ESP_ERROR_CHECK(wifi_manager_connect());
    ESP_ERROR_CHECK(audio_mic_init());
    ESP_ERROR_CHECK(audio_speaker_init(CONFIG_HOME_AI_TTS_SAMPLE_RATE_HZ));
    ESP_ERROR_CHECK(wake_detector_init());

    ESP_LOGI(TAG, "Ready. Waiting for wake word.");

    while (true) {
        esp_err_t err = wake_detector_wait(portMAX_DELAY);
        if (err == ESP_OK) {
            ESP_LOGI(TAG, "Wake detected");
            run_one_conversation_turn();
            ESP_LOGI(TAG, "Turn complete. Waiting again.");
        }
    }
}

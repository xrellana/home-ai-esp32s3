#include "wake_detector.h"

#include <stdbool.h>
#include <stdlib.h>

#include "audio_mic.h"
#include "esp_log.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#if CONFIG_HOME_AI_ENABLE_WAKENET
#include "esp_afe_sr_iface.h"
#include "esp_afe_sr_models.h"
#include "model_path.h"
#endif

static const char *TAG = "wake_detector";

#define WAKE_EVENT_BIT BIT0

#if CONFIG_HOME_AI_ENABLE_WAKENET
static const esp_afe_sr_iface_t *s_afe_handle;
static esp_afe_sr_data_t *s_afe_data;
static EventGroupHandle_t s_wake_events;
static TaskHandle_t s_feed_task;
static TaskHandle_t s_detect_task;
static volatile bool s_running;
static volatile bool s_paused = true;

static void wake_feed_task(void *arg)
{
    (void)arg;

    const int feed_chunksize = s_afe_handle->get_feed_chunksize(s_afe_data);
    const int feed_channels = s_afe_handle->get_feed_channel_num(s_afe_data);
    const size_t sample_count = (size_t)feed_chunksize * (size_t)feed_channels;
    int16_t *feed_buffer = calloc(sample_count, sizeof(int16_t));
    if (feed_buffer == NULL) {
        ESP_LOGE(TAG, "No memory for WakeNet feed buffer");
        vTaskDelete(NULL);
        return;
    }

    ESP_LOGI(TAG, "WakeNet feed task: chunks=%d channels=%d", feed_chunksize, feed_channels);

    while (s_running) {
        if (s_paused) {
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }

        size_t samples_read = 0;
        esp_err_t err = audio_mic_read_pcm16(feed_buffer, sample_count, &samples_read, 1000);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "Wake feed read failed: %s", esp_err_to_name(err));
            continue;
        }
        if (samples_read != sample_count) {
            continue;
        }

        s_afe_handle->feed(s_afe_data, feed_buffer);
    }

    free(feed_buffer);
    vTaskDelete(NULL);
}

static void wake_detect_task(void *arg)
{
    (void)arg;

    ESP_LOGI(TAG, "WakeNet detect task started");

    while (s_running) {
        if (s_paused) {
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }

        afe_fetch_result_t *result = s_afe_handle->fetch(s_afe_data);
        if (result == NULL || result->ret_value == ESP_FAIL) {
            ESP_LOGW(TAG, "WakeNet fetch failed");
            continue;
        }

        bool detected = false;
        if (result->raw_data_channels == 1 && result->wakeup_state == WAKENET_DETECTED) {
            detected = true;
        } else if (result->raw_data_channels > 1 &&
                   result->wakeup_state == WAKENET_CHANNEL_VERIFIED) {
            detected = true;
        }

        if (detected) {
            s_paused = true;
            s_afe_handle->disable_wakenet(s_afe_data);
            ESP_LOGI(TAG, "Wake word detected");
            xEventGroupSetBits(s_wake_events, WAKE_EVENT_BIT);
        }
    }

    vTaskDelete(NULL);
}
#endif

esp_err_t wake_detector_init(void)
{
#if CONFIG_HOME_AI_ENABLE_WAKENET
    s_wake_events = xEventGroupCreate();
    if (s_wake_events == NULL) {
        return ESP_ERR_NO_MEM;
    }

    srmodel_list_t *models = esp_srmodel_init("model");
    if (models == NULL) {
        ESP_LOGE(TAG, "Failed to load ESP-SR models from partition label 'model'");
        return ESP_ERR_NOT_FOUND;
    }

    afe_config_t *afe_config = afe_config_init("M", models, AFE_TYPE_SR, AFE_MODE_LOW_COST);
    if (afe_config == NULL) {
        ESP_LOGE(TAG, "Failed to initialize AFE config");
        return ESP_ERR_NO_MEM;
    }

    afe_config_print(afe_config);
    s_afe_handle = esp_afe_handle_from_config(afe_config);
    if (s_afe_handle == NULL) {
        ESP_LOGE(TAG, "Failed to get AFE handle");
        afe_config_free(afe_config);
        return ESP_FAIL;
    }

    s_afe_data = s_afe_handle->create_from_config(afe_config);
    afe_config_free(afe_config);
    if (s_afe_data == NULL) {
        ESP_LOGE(TAG, "Failed to create AFE instance");
        return ESP_FAIL;
    }

    s_running = true;
    s_paused = true;

    BaseType_t ok = xTaskCreatePinnedToCore(
        wake_feed_task, "wake_feed", 8 * 1024, NULL, 5, &s_feed_task, 0);
    if (ok != pdPASS) {
        return ESP_ERR_NO_MEM;
    }

    ok = xTaskCreatePinnedToCore(
        wake_detect_task, "wake_detect", 8 * 1024, NULL, 5, &s_detect_task, 1);
    if (ok != pdPASS) {
        return ESP_ERR_NO_MEM;
    }

    ESP_LOGI(TAG, "ESP-SR WakeNet is ready. Select wake word model in ESP Speech Recognition menuconfig.");
#else
    ESP_LOGW(TAG, "WakeNet disabled. Debug auto-wake is the only wake source.");
#endif
    return ESP_OK;
}

esp_err_t wake_detector_wait(TickType_t timeout_ticks)
{
#if CONFIG_HOME_AI_ENABLE_WAKENET
    if (s_wake_events == NULL || s_afe_handle == NULL || s_afe_data == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    xEventGroupClearBits(s_wake_events, WAKE_EVENT_BIT);
    s_afe_handle->enable_wakenet(s_afe_data);
    s_paused = false;

    EventBits_t bits = xEventGroupWaitBits(
        s_wake_events, WAKE_EVENT_BIT, pdTRUE, pdFALSE, timeout_ticks);

    if (bits & WAKE_EVENT_BIT) {
        // Let the feed task exit its current I2S read before recorder starts using the mic.
        vTaskDelay(pdMS_TO_TICKS(60));
        return ESP_OK;
    }

    s_paused = true;
    return ESP_ERR_TIMEOUT;
#else
#if CONFIG_HOME_AI_DEBUG_AUTO_WAKE_PERIOD_MS > 0
    vTaskDelay(pdMS_TO_TICKS(CONFIG_HOME_AI_DEBUG_AUTO_WAKE_PERIOD_MS));
    ESP_LOGW(TAG, "Debug auto-wake fired");
    return ESP_OK;
#else
    vTaskDelay(pdMS_TO_TICKS(5000));
    ESP_LOGW(TAG, "WakeNet is disabled and debug auto-wake is 0; still waiting");
    return ESP_ERR_TIMEOUT;
#endif
#endif
}

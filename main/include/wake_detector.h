#pragma once

#include "esp_err.h"
#include "freertos/FreeRTOS.h"

esp_err_t wake_detector_init(void);
esp_err_t wake_detector_wait(TickType_t timeout_ticks);

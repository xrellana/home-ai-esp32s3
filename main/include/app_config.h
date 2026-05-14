#pragma once

#include <stddef.h>

#include "sdkconfig.h"

#define HOME_AI_MIC_SAMPLE_RATE_HZ      16000
#define HOME_AI_MIC_CHANNELS            1
#define HOME_AI_MIC_BITS_PER_SAMPLE     16
#define HOME_AI_RECORDER_CHUNK_MS       20
#define HOME_AI_TTS_CHANNELS            1
#define HOME_AI_TTS_BITS_PER_SAMPLE     16

#define HOME_AI_MAX_RESPONSE_AUDIO_BYTES ((size_t)CONFIG_HOME_AI_MAX_RESPONSE_AUDIO_KB * 1024U)

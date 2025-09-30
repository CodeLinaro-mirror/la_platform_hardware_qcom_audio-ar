/*
 * Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 */

#define LOG_TAG "AHAL_BTSink_QTI"
//#define LOG_NDEBUG 0

#include <cutils/str_parms.h>
#include <errno.h>
#include <math.h>
#include <log/log.h>
#include <pthread.h>
#include "PalApi.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CHANNELS 2
#define BIT_WIDTH 16
#define SAMPLE_RATE 48000

#define AUDIO_PARAMETER_BTSINK_ENABLE "btsink_enable"
#define AUDIO_PARAMETER_BTSINK_VOLUME "btsink_volume"

#define VOLUME_MAX_INPUT 15.0f
#define VOLUME_MIN 0.0f
#define VOLUME_MAX 1.0f

#define CHANNEL_MASK_STEREO 0x03
#define NUM_PAL_DEVICES 2

struct btsink_module {
    bool running;
    float volume;
    pal_stream_handle_t* stream_handle;
    pthread_mutex_t lock;
};

static struct btsink_module btsink = {
    .running = false,
    .volume = 5.0f,
    .stream_handle = NULL,
    .lock = PTHREAD_MUTEX_INITIALIZER
};

int32_t btsink_set_volume(float value)
{
    int32_t ret = -1;
    struct pal_volume_data *pal_volume = NULL;
    float normalized_volume;

    ALOGD("%s: %d: Enter, value=%f", __func__, __LINE__, value);

    pthread_mutex_lock(&btsink.lock);

    btsink.volume = value;

    if (!btsink.running) {
        ALOGE("%s: %d: BT Sink not in running state", __func__, __LINE__);
        ret = -EACCES;
        goto exit;
    }

    // Normalize volume from 0-15 range to 0.0-1.0 range
    if (value < VOLUME_MIN) {
        ALOGD("%s: %d: Volume (%f) under minimum, clamping to 0.0", __func__, __LINE__, value);
        normalized_volume = VOLUME_MIN;
    } else if (value > VOLUME_MAX_INPUT) {
        ALOGD("%s: %d: Volume (%f) over maximum, clamping to 1.0", __func__, __LINE__, value);
        normalized_volume = VOLUME_MAX;
    } else {
        normalized_volume = value / VOLUME_MAX_INPUT;
    }

    pal_volume = (struct pal_volume_data *)calloc(1,
                    sizeof(struct pal_volume_data) +
                    sizeof(struct pal_channel_vol_kv));
    if (!pal_volume) {
        ALOGE("%s: %d: Failed to allocate memory for volume data", __func__, __LINE__);
        ret = -ENOMEM;
        goto exit;
    }

    pal_volume->no_of_volpair = 1;
    pal_volume->volume_pair[0].channel_mask = CHANNEL_MASK_STEREO;
    pal_volume->volume_pair[0].vol = normalized_volume;

    ALOGD("%s: %d: Setting BT Sink volume to %f", __func__, __LINE__, normalized_volume);

    ret = pal_stream_set_volume(btsink.stream_handle, pal_volume);
    if (ret)
        ALOGE("%s: %d: pal_stream_set_volume failed %d", __func__, __LINE__, ret);

exit:
    if (pal_volume)
        free(pal_volume);
    pthread_mutex_unlock(&btsink.lock);

    ALOGD("%s: %d: Exit, ret %d", __func__, __LINE__, ret);

    return ret;
}

int32_t start_btsink(struct str_parms *parms __unused)
{
    struct pal_stream_attributes stream_attr;
    struct pal_channel_info ch_info;
    struct pal_device pal_devs[NUM_PAL_DEVICES];
    int32_t ret = -1;
    pal_stream_handle_t* temp_handle = NULL;

    ALOGD("%s: %d: Enter", __func__, __LINE__);

    pthread_mutex_lock(&btsink.lock);

    if (btsink.running) {
        ALOGD("%s: %d: BT Sink already running", __func__, __LINE__);
        pthread_mutex_unlock(&btsink.lock);
        return 0;
    }

    ch_info.channels = CHANNELS;
    ch_info.ch_map[0] = PAL_CHMAP_CHANNEL_FL;
    ch_info.ch_map[1] = PAL_CHMAP_CHANNEL_FR;

    memset(&stream_attr, 0, sizeof(stream_attr));
    stream_attr.type = PAL_STREAM_LOOPBACK;
    stream_attr.info.opt_stream_info.loopback_type = PAL_STREAM_LOOPBACK_PCM;
    stream_attr.direction = PAL_AUDIO_INPUT_OUTPUT;

    stream_attr.in_media_config.sample_rate = SAMPLE_RATE;
    stream_attr.in_media_config.bit_width = BIT_WIDTH;
    stream_attr.in_media_config.ch_info = ch_info;
    stream_attr.in_media_config.aud_fmt_id = PAL_AUDIO_FMT_PCM_S16_LE;

    stream_attr.out_media_config.sample_rate = SAMPLE_RATE;
    stream_attr.out_media_config.bit_width = BIT_WIDTH;
    stream_attr.out_media_config.ch_info = ch_info;
    stream_attr.out_media_config.aud_fmt_id = PAL_AUDIO_FMT_PCM_S16_LE;

    memset(&pal_devs[0], 0, sizeof(pal_devs[0]));
    pal_devs[0].id = PAL_DEVICE_IN_BLUETOOTH_A2DP;
    pal_devs[0].config.sample_rate = SAMPLE_RATE;
    pal_devs[0].config.bit_width = BIT_WIDTH;
    pal_devs[0].config.ch_info = ch_info;
    pal_devs[0].config.aud_fmt_id = PAL_AUDIO_FMT_PCM_S16_LE;

    memset(&pal_devs[1], 0, sizeof(pal_devs[1]));
    pal_devs[1].id = PAL_DEVICE_OUT_SPEAKER;
    pal_devs[1].config.sample_rate = SAMPLE_RATE;
    pal_devs[1].config.bit_width = BIT_WIDTH;
    pal_devs[1].config.ch_info = ch_info;
    pal_devs[1].config.aud_fmt_id = PAL_AUDIO_FMT_PCM_S16_LE;
    strlcpy(pal_devs[1].custom_config.custom_key, "btsink-usecase",
        sizeof(pal_devs[1].custom_config.custom_key));

    ret = pal_stream_open(&stream_attr, NUM_PAL_DEVICES, pal_devs,
            0, NULL, NULL, 0, &temp_handle);
    if (ret != 0) {
        ALOGE("%s: %d: pal_stream_open failed: %d", __func__, __LINE__, ret);
        pthread_mutex_unlock(&btsink.lock);
        return ret;
    }

    ret = pal_stream_start(temp_handle);
    if (ret != 0) {
        ALOGE("%s: %d: pal_stream_start failed: %d", __func__, __LINE__, ret);
        pal_stream_close(temp_handle);
        pthread_mutex_unlock(&btsink.lock);
        return ret;
    }

    // Update state only after successful start
    btsink.stream_handle = temp_handle;
    btsink.running = true;

    pthread_mutex_unlock(&btsink.lock);

    btsink_set_volume(btsink.volume);

    ALOGD("%s: %d: Exit, ret %d", __func__, __LINE__, ret);

    return ret;
}

int32_t stop_btsink()
{
    int32_t ret = -1;

    ALOGD("%s: %d: Enter", __func__, __LINE__);

    pthread_mutex_lock(&btsink.lock);

    if (!btsink.running) {
        ALOGE("%s: %d: BT Sink not in running state", __func__, __LINE__);
        pthread_mutex_unlock(&btsink.lock);
        return -EACCES;
    }

    if (btsink.stream_handle) {
        ret = pal_stream_stop(btsink.stream_handle);
        if (ret != 0) {
            ALOGE("%s: %d: pal_stream_stop failed: %d", __func__, __LINE__, ret);
        }

        ret = pal_stream_close(btsink.stream_handle);
        if (ret != 0) {
            ALOGE("%s: %d: pal_stream_close failed: %d", __func__, __LINE__, ret);
        }
    }

    btsink.stream_handle = NULL;
    btsink.running = false;

    pthread_mutex_unlock(&btsink.lock);

    ALOGD("%s: %d: Exit, ret %d", __func__, __LINE__, ret);

    return ret;
}

void btsink_set_parameters(struct str_parms *parms)
{
    int32_t ret = 0;
    char value[32] = {0};
    float vol = 0.0f;

    if (!parms) {
        ALOGE("%s: %d: Invalid parameters", __func__, __LINE__);
        return;
    }

    ALOGD("%s: %d: Enter", __func__, __LINE__);

    ret = str_parms_get_str(parms, AUDIO_PARAMETER_BTSINK_ENABLE,
                            value, sizeof(value));
    if (ret >= 0) {
        if ((strcmp(value, "true") == 0) && !btsink.running) {
            ret = start_btsink(parms);
            if (ret != 0) {
                ALOGE("%s: %d: start_btsink failed: %d", __func__, __LINE__, ret);
            }
        } else if ((strcmp(value, "false") == 0) && btsink.running) {
            ret = stop_btsink();
            if (ret != 0) {
                ALOGE("%s: %d: stop_btsink failed: %d", __func__, __LINE__, ret);
            }
        }
    }

    memset(value, 0, sizeof(value));
    ret = str_parms_get_str(parms, AUDIO_PARAMETER_BTSINK_VOLUME,
                            value, sizeof(value));
    if (ret >= 0) {
        ALOGD("%s: %d: Setting volume parameter", __func__, __LINE__);
        if (sscanf(value, "%f", &vol) != 1) {
            ALOGE("%s: %d: Failed to parse btsink volume: %s", __func__, __LINE__, value);
            return;
        }

        ret = btsink_set_volume(vol);
        if (ret != 0) {
            ALOGE("%s: %d: btsink_set_volume failed: %d", __func__, __LINE__, ret);
        }
    }

    ALOGD("%s: %d: Exit", __func__, __LINE__);
}
#ifdef __cplusplus
}
#endif

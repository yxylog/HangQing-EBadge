/*
 * XiaoQi Stock Assistant - SDGOODS port
 * Derived in part from XiaoQi-Stock-Assistant (Apache-2.0) and SDGOODS-ESP32S3 (Apache-2.0).
 * SPDX-License-Identifier: Apache-2.0
 */

#include "app.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static uint32_t s_volume = 40;

unsigned speaker_volume(void) { return __atomic_load_n(&s_volume, __ATOMIC_RELAXED); }
bool opening_enabled(void) { return false; }
bool opening_preview(void) { return false; }
bool audio_preferences(unsigned level, bool enabled)
{
    (void)enabled;
    if (level > 100) return false;
    __atomic_store_n(&s_volume, level, __ATOMIC_RELAXED);
    nvs_handle_t h;
    if (nvs_open("stock", NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_u32(h, "volume", level);
        nvs_commit(h);
        nvs_close(h);
    }
    return true;
}
void voice_start(i2c_master_bus_handle_t bus) { (void)bus; }
void voice_listen(void)
{
    xSemaphoreTake(app_mutex, portMAX_DELAY);
    app.voice_state = VOICE_ERROR;
    ++app.voice_revision;
    xSemaphoreGive(app_mutex);
}

/*
 * XiaoQi Stock Assistant - SDGOODS port
 * Derived in part from XiaoQi-Stock-Assistant (Apache-2.0) and SDGOODS-ESP32S3 (Apache-2.0).
 * SPDX-License-Identifier: Apache-2.0
 */

#include "app.h"
#include "esp_app_desc.h"
#include "nvs.h"

void update_boot(void) {}
void update_heartbeat(void) {}
void update_request(void) {}
UpdateInfo update_status(void)
{
    UpdateInfo info = {.state = FW_IDLE, .percent = 0};
    const esp_app_desc_t *d = esp_app_get_description();
    snprintf(info.version, sizeof(info.version), "%s", d && d->version[0] ? d->version : "1.0.0");
    return info;
}
bool update_busy(void) { return false; }
esp_err_t update_set_url(const char *url)
{
    nvs_handle_t h;
    esp_err_t r = nvs_open("stock", NVS_READWRITE, &h);
    if (r != ESP_OK) return r;
    r = nvs_set_str(h, "ota_url", url ? url : "");
    if (r == ESP_OK) r = nvs_commit(h);
    nvs_close(h);
    return r;
}
esp_err_t fleet_bind(const char *value)
{
    (void)value;
    return ESP_ERR_NOT_SUPPORTED;
}

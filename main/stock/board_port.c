/*
 * XiaoQi Stock Assistant - SDGOODS port
 * Derived in part from XiaoQi-Stock-Assistant (Apache-2.0) and SDGOODS-ESP32S3 (Apache-2.0).
 * SPDX-License-Identifier: Apache-2.0
 */

#include "app.h"
#include <string.h>
#include "nvs.h"
#include "lvgl.h"
#include "sdgoods_lcd.h"
#include "sdgoods_power.h"
#include "sdgoods_app_shell.h"

static unsigned s_brightness = 60;
static volatile bool s_display_on = true;

unsigned board_brightness(void)
{
    if (!sdgoods_power_is_suspended()) {
        uint8_t cur = sdgoods_lcd_get_backlight();
        if (cur >= 5 && cur <= 100) s_brightness = cur;
    }
    return s_brightness;
}

bool board_display_on(void) { return !sdgoods_power_is_suspended(); }

bool board_set_brightness(unsigned level, bool save)
{
    if (level < 5 || level > 100) return false;
    s_brightness = level;
    if (!sdgoods_power_is_suspended()) sdgoods_lcd_set_backlight((uint8_t)level);
    if (!save) return true;
    nvs_handle_t h;
    if (nvs_open("stock", NVS_READWRITE, &h) != ESP_OK) return false;
    bool ok = nvs_set_u8(h, "brightness", (uint8_t)s_brightness) == ESP_OK && nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
}

static void set_screen_on(bool on)
{
    if (on) {
        if (sdgoods_power_is_suspended()) sdgoods_power_suspend_toggle();
        sdgoods_lcd_set_backlight((uint8_t)s_brightness);
        s_display_on = true;
        market_display_state(true);
        lv_obj_invalidate(lv_scr_act());
    } else {
        market_display_state(false);
        if (!sdgoods_power_is_suspended()) sdgoods_power_suspend_toggle();
        s_display_on = false;
    }
}

void board_start(void)
{
    nvs_handle_t h;
    if (nvs_open("stock", NVS_READONLY, &h) == ESP_OK) {
        uint8_t saved = 0;
        if (nvs_get_u8(h, "brightness", &saved) == ESP_OK && saved >= 5 && saved <= 100)
            s_brightness = saved;
        nvs_close(h);
    }
    s_display_on = true;
    if (sdgoods_power_is_suspended()) sdgoods_power_suspend_toggle();
    sdgoods_lcd_set_backlight((uint8_t)s_brightness);
}

bool board_power_short_action(void)
{
    /* CC overlays and menu belong to the platform. */
    extern bool sdgoods_cc_power_short(void);
    if (sdgoods_cc_power_short()) return true;
    if (sdgoods_app_shell_menu_is_open()) return false;

    if (!board_display_on()) {
        set_screen_on(true);
        return true;
    }
    if (screen_power_back()) return true;
    set_screen_on(false);
    return true;
}

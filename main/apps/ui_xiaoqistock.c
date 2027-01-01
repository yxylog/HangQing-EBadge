/*
 * XiaoQi Stock Assistant - SDGOODS port
 * Derived in part from XiaoQi-Stock-Assistant (Apache-2.0) and SDGOODS-ESP32S3 (Apache-2.0).
 * SPDX-License-Identifier: Apache-2.0
 */

#include "ui_xiaoqistock.h"
#include "app.h"
#include "lvgl.h"
#include "sdgoods_board.h"

static lv_obj_t *s_scr;
static bool s_started;

static void on_menu_exit(void)
{
    /* Screen graph stays owned by LVGL; platform switches screens. */
}
static void on_pause(void) {}
static void on_resume(void) {}

void ui_xiaoqistock_start(void)
{
    if (s_started && s_scr) {
        lv_scr_load(s_scr);
        return;
    }
    s_scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(s_scr, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_scr, LV_OPA_COVER, 0);
    lv_obj_clear_flag(s_scr, LV_OBJ_FLAG_SCROLLABLE);
    lv_scr_load(s_scr);

    screen_start();

    sdgoods_app_shell_bind(s_scr);
    sdgoods_app_shell_set_exit_cb(on_menu_exit);
    sdgoods_app_shell_set_pause_cb(on_pause);
    sdgoods_app_shell_set_resume_cb(on_resume);
    s_started = true;
}

void ui_xiaoqistock_poll(void)
{
}

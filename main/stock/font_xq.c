/*
 * XiaoQi Stock Assistant - SDGOODS port
 * External CJK font loaded from appdata FATFS via LVGL's stdio filesystem driver.
 * SPDX-License-Identifier: Apache-2.0
 */
#include "app.h"
#include "font_xq.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "sdkconfig.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "lvgl.h"
#include "src/font/lv_font_loader.h"
#include "sdgoods_app_sdk.h"
#include "sdgoods_lvgl.h"

LV_FONT_DECLARE(cn_font_16);
LV_FONT_DECLARE(lv_font_montserrat_48);

#define FONT_FILE_NAME "stock_cjk_20.bin"
#define FONT_MAX_BYTES (12u * 1024u * 1024u)

static bool s_font_loaded;
static size_t s_font_bytes;
static lv_font_t *s_current_font;

lv_font_t stock_font;
lv_font_t clock_font;

static bool font_has_text(lv_font_t *font, const char *utf8)
{
    const uint8_t *p = (const uint8_t *)utf8;
    while (*p) {
        uint32_t cp = 0;
        int n = 1;
        if (*p < 0x80) cp = *p;
        else if ((*p & 0xE0) == 0xC0 && p[1]) { cp = ((*p & 0x1F) << 6) | (p[1] & 0x3F); n = 2; }
        else if ((*p & 0xF0) == 0xE0 && p[1] && p[2]) {
            cp = ((*p & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F); n = 3;
        } else break;
        lv_font_glyph_dsc_t gd;
        if (!lv_font_get_glyph_dsc(font, &gd, cp, 0) || (gd.box_w == 0 && cp != ' ')) return false;
        p += n;
    }
    return true;
}

/* Convert POSIX FATFS path to LVGL stdio path, same rule as platform fontpack. */
static bool to_lvgl_stdio_path(const char *posix, char *out, size_t cap)
{
    const char *base = CONFIG_LV_FS_STDIO_PATH;
    size_t bl = strlen(base);
    if (strncmp(posix, base, bl) != 0) return false;
    int n = snprintf(out, cap, "%c:%s", (char)CONFIG_LV_FS_STDIO_LETTER, posix + bl);
    return n > 0 && (size_t)n < cap;
}

static lv_font_t *load_font_from_posix(const char *path, size_t *out_size)
{
    struct stat st;
    if (stat(path, &st) != 0 || st.st_size < 4096 || st.st_size > (long)FONT_MAX_BYTES) return NULL;
    char lvpath[224];
    if (!to_lvgl_stdio_path(path, lvpath, sizeof(lvpath))) return NULL;
    lv_font_t *font = lv_font_load(lvpath);
    if (!font) {
        ESP_LOGW("xq-font", "lv_font_load failed: %s", lvpath);
        return NULL;
    }
    if (!font_has_text(font, "现货黄金兑美离岸赣锋锂业0123456789.")) {
        ESP_LOGW("xq-font", "font selfcheck failed");
        lv_font_free(font);
        return NULL;
    }
    if (out_size) *out_size = (size_t)st.st_size;
    return font;
}

static bool font_paths(char *final_path, size_t cap, char *tmp_path, size_t tmp_cap)
{
    char dir[96];
    const char *app_id = esp_app_get_description()->project_name;
    esp_err_t r = sdgoods_appdata_begin(app_id, dir, sizeof(dir));
    if (r != ESP_OK) {
        ESP_LOGW("xq-font", "appdata begin failed: %s", esp_err_to_name(r));
        return false;
    }
    snprintf(final_path, cap, "%s/%s", dir, FONT_FILE_NAME);
    if (tmp_path) snprintf(tmp_path, tmp_cap, "%s/%s.tmp", dir, FONT_FILE_NAME);
    return true;
}

void stock_font_init(void)
{
    stock_font = cn_font_16;
    clock_font = lv_font_montserrat_48;
    s_font_loaded = false;
    s_font_bytes = 0;
    s_current_font = NULL;

    char final_path[160];
    if (font_paths(final_path, sizeof(final_path), NULL, 0)) {
        size_t sz = 0;
        lv_font_t *f = load_font_from_posix(final_path, &sz);
        if (f) {
            s_current_font = f;
            stock_font = *f;
            stock_font.fallback = &cn_font_16;
            s_font_loaded = true;
            s_font_bytes = sz;
            ESP_LOGI("xq-font", "external CJK font loaded (%u B)", (unsigned)sz);
        } else {
            ESP_LOGI("xq-font", "external CJK font not present yet; using built-in subset");
        }
    }
}

bool stock_font_loaded(void) { return s_font_loaded; }
size_t stock_font_bytes(void) { return s_font_bytes; }

typedef struct {
    lv_font_t *font;
    size_t bytes;
} font_apply_job_t;

/* Runs on LVGL thread immediately before lv_timer_handler: no drawing in progress. */
static void apply_font_cb(void *arg)
{
    font_apply_job_t *job = (font_apply_job_t *)arg;
    if (job && job->font) {
        lv_font_t *old = s_current_font;
        s_current_font = job->font;
        stock_font = *job->font;
        stock_font.fallback = &cn_font_16;
        s_font_loaded = true;
        s_font_bytes = job->bytes;
        if (old) lv_font_free(old); /* labels point to &stock_font, never to the old heap copy */
        screen_reload_fonts();      /* rebuild labels so LVGL cached label widths/dot-strings refresh */
        ESP_LOGI("xq-font", "external CJK font applied (%u B)", (unsigned)job->bytes);
    }
    free(job);
}

esp_err_t xq_font_http_upload(httpd_req_t *request)
{
    if (request->content_len < 4096 || request->content_len > (int)FONT_MAX_BYTES) {
        return httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Bad font size");
    }
    char final_path[160], tmp_path[160];
    if (!font_paths(final_path, sizeof(final_path), tmp_path, sizeof(tmp_path))) {
        return httpd_resp_send_err(request, HTTPD_500_INTERNAL_SERVER_ERROR, "appdata unavailable");
    }
    FILE *fp = fopen(tmp_path, "wb");
    if (!fp) return httpd_resp_send_err(request, HTTPD_500_INTERNAL_SERVER_ERROR, "open failed");

    char *buf = malloc(4096);
    if (!buf) { fclose(fp); remove(tmp_path); return httpd_resp_send_err(request, HTTPD_500_INTERNAL_SERVER_ERROR, "no mem"); }
    size_t left = (size_t)request->content_len;
    bool ok = true;
    while (left > 0) {
        int n = httpd_req_recv(request, buf, left > 4096 ? 4096 : (int)left);
        if (n <= 0) { ok = false; break; }
        if (fwrite(buf, 1, (size_t)n, fp) != (size_t)n) { ok = false; break; }
        left -= (size_t)n;
    }
    free(buf);
    if (fclose(fp) != 0) ok = false;
    if (!ok || left != 0) {
        remove(tmp_path);
        return httpd_resp_send_err(request, HTTPD_500_INTERNAL_SERVER_ERROR, "upload incomplete");
    }
    /* Rename into place only after full stream landed; validate by loading it. */
    char prev_path[176];
    snprintf(prev_path, sizeof(prev_path), "%s.prev", final_path);
    remove(prev_path);
    rename(final_path, prev_path); /* ignore ENOENT on first install */

    if (rename(tmp_path, final_path) != 0) {
        rename(prev_path, final_path);
        return httpd_resp_send_err(request, HTTPD_500_INTERNAL_SERVER_ERROR, "rename failed");
    }

    size_t sz = 0;
    lv_font_t *nf = load_font_from_posix(final_path, &sz);
    if (!nf) {
        remove(final_path);
        rename(prev_path, final_path); /* restore previous good font file on failure */
        return httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "font validation failed");
    }
    remove(prev_path);

    font_apply_job_t *job = calloc(1, sizeof(*job));
    if (job) { job->font = nf; job->bytes = sz; }
    if (!job || !sdgoods_lvgl_post(apply_font_cb, job)) {
        if (job) free(job);
        lv_font_free(nf);
        return httpd_resp_send_err(request, HTTPD_500_INTERNAL_SERVER_ERROR, "ui queue full");
    }
    httpd_resp_set_type(request, "application/json");
    return httpd_resp_sendstr(request, "{\"ok\":true}");
}

esp_err_t xq_font_http_status(httpd_req_t *request)
{
    char body[128];
    snprintf(body, sizeof(body), "{\"loaded\":%s,\"bytes\":%u}",
             s_font_loaded ? "true" : "false", (unsigned)s_font_bytes);
    httpd_resp_set_type(request, "application/json");
    return httpd_resp_sendstr(request, body);
}

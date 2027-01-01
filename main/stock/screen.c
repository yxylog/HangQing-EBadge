#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include "app.h"
#include "esp_app_desc.h"
#include "esp_mac.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"

enum { ROWS_PER_PAGE = 4, DISPLAY_DIAMETER = 466 };
enum { OVERVIEW_PRICE_WIDTH = 102 };
enum { ACTION_Y = 377, ACTION_WIDTH = 112, ACTION_HEIGHT = 54, ACTION_GAP = 12,
       ACTION_LEFT = (DISPLAY_DIAMETER - 2 * ACTION_WIDTH - ACTION_GAP) / 2,
       ACTION_RIGHT = ACTION_LEFT + ACTION_WIDTH + ACTION_GAP };
enum { BG = 0x050a0e, CARD = 0x101b22, TEXT = 0xf1f7f7, MUTED = 0x9aacb6,
       MINT = 0x70e5cb, RISE = 0xff667b, FALL = 0x51daa2, WARN = 0xffcd72 };
typedef enum { WATCHLIST, QUOTE, NEWS_PAGE, ARTICLE_PAGE, SETTINGS_PAGE, MANAGE_PAGE, EDIT_PAGE, REMOVE_PAGE, LOOKUP_PAGE, OVERVIEW, OVERVIEW_PICKER, UPDATE_PAGE, WIFI_LIST, WIFI_PASSWORD, WIFI_PROGRESS, JOIN_WIFI, JOIN_WEB, ABOUT_PAGE, ADMIN_PAGE, RESET_PAGE } Page;

typedef struct {
    lv_obj_t *name;
    lv_obj_t *period;
    lv_obj_t *price;
    lv_obj_t *plot;
    lv_obj_t *message;
} OverviewTile;

static unsigned rows = 3;
static uint32_t last_turn;
static bool chart_dirty, tile_dirty[OVERVIEW_COUNT];

static Page page;
static Page settings_return;
static Page quote_return;
static unsigned watch_page;
static unsigned picker_page;
static OverviewSymbols picker_selection;
static size_t picker_count;
static char selected[SYMBOL_SIZE];
static bool temporary_selection;
static ChartPeriod cn_period;
static char input_code[SYMBOL_SIZE];
static unsigned input_market;
static bool can_add;
static Page lookup_return = WATCHLIST;
static char editing[SYMBOL_SIZE];
static char managed[WATCH_LIMIT][SYMBOL_SIZE];
static char managed_names[WATCH_LIMIT][64];
static int32_t manage_scroll;
static lv_obj_t *manage_list;
static lv_obj_t *input_digits;
static lv_obj_t *input_hint;
static lv_obj_t *period_button;
static lv_obj_t *pin_button;
static Article opened_article;
static lv_obj_t *root;
static lv_obj_t *title;
static lv_obj_t *status;
static lv_obj_t *pagination;
static lv_obj_t *empty;
static lv_obj_t *row_box[ROWS_PER_PAGE];
static lv_obj_t *row_name[ROWS_PER_PAGE];
static lv_obj_t *row_code[ROWS_PER_PAGE];
static lv_obj_t *row_price[ROWS_PER_PAGE];
static lv_obj_t *row_pct[ROWS_PER_PAGE];
static char row_symbol[ROWS_PER_PAGE][SYMBOL_SIZE];
static lv_obj_t *price;
static lv_obj_t *change;
static lv_obj_t *plot;
static lv_obj_t *chart_top;
static lv_obj_t *clock_panel, *clock_time, *clock_date, *home_time;
static bool clock_visible;
static lv_obj_t *chart_bottom;
static lv_obj_t *news_box[NEWS_LIMIT];
static lv_obj_t *news_title[NEWS_LIMIT];
static lv_obj_t *news_meta[NEWS_LIMIT];
static lv_obj_t *news_retry;
static lv_obj_t *setup_address;
static lv_obj_t *setup_key;
static lv_obj_t *setup_note;
static lv_obj_t *notice_box;
static lv_obj_t *notice_label;
static lv_obj_t *settings_pull;
static News *news_snapshot;
static lv_obj_t *news_list, *battery_label;
static int32_t news_offset;
static Chart *chart_snapshot;
static Chart *overview_snapshot;
static OverviewTile overview_tiles[OVERVIEW_COUNT];
static uint32_t rendered_revision = UINT32_MAX;
static uint32_t rendered_settings;
static bool clock_ready;
static uint32_t displayed_voice_revision;
static uint32_t notice_started;
static uint32_t notice_duration;


static int q_scale(int v)
{
    return (int)((long long)v * 360 / 466);
}

static bool q_color_eq(lv_color_t a, lv_color_t b)
{
    return a.full == b.full;
}

static void q_set_state(lv_obj_t *object, lv_state_t state, bool on)
{
    if (on) lv_obj_add_state(object, state);
    else lv_obj_clear_state(object, state);
}

/* Scale 466-nominal geometry into the 360x360 circle. Direct children of root/top
 * are additionally fitted to the circle chord so top/bottom corners never clip. */
static void q_rect(lv_obj_t *parent, int nx, int ny, int nw, int nh, int *ox, int *oy, int *ow, int *oh)
{
    if (nw >= 450 && nh >= 450) { *ox = 0; *oy = 0; *ow = 360; *oh = 360; return; }
    int x = q_scale(nx), y = q_scale(ny);
    int w = LV_MAX(1, q_scale(nw)), h = LV_MAX(1, q_scale(nh));
    bool top = (parent == root || parent == lv_layer_top() || parent == lv_scr_act());
    if (top) {
        int top_edge = y;
        int bottom_edge = y + h;
        int dy1 = abs(top_edge - 180), dy2 = abs(bottom_edge - 180);
        int dy = LV_MAX(dy1, dy2);
        const double r = 170.0;
        int maxw = (dy >= (int)r - 4) ? 80 : (int)(2.0 * sqrt(r * r - (double)dy * dy) - 12.0);
        if (maxw < 24) maxw = 24;
        if (w > maxw) w = maxw;
        int left_limit = 180 - maxw / 2;
        int right_limit = left_limit + maxw - w;
        if (x < left_limit) x = left_limit;
        if (x > right_limit) x = right_limit;
        if (y < 2) y = 2;
        if (y + h > 358) y = LV_MAX(2, 358 - h);
    } else {
        int pw = lv_obj_get_style_width(parent, 0);
        if (pw <= 0) pw = lv_obj_get_width(parent);
        if (pw > 0) {
            if (x < 0) x = 0;
            if (x < pw - 4 && x + w > pw - 2) w = LV_MAX(8, pw - x - 2);
        }
    }
    *ox = x; *oy = y; *ow = w; *oh = h;
}

static void q_place(lv_obj_t *object, int nx, int ny, int nw, int nh)
{
    int x, y, w, h;
    q_rect(lv_obj_get_parent(object), nx, ny, nw, nh, &x, &y, &w, &h);
    lv_obj_set_pos(object, x, y);
    lv_obj_set_size(object, w, h);
}

static lv_obj_t *label(lv_obj_t *parent, int x, int y, int width, const lv_font_t *font,
                       uint32_t color, const char *text)
{
    lv_obj_t *object = lv_label_create(parent);
    if (font == &lv_font_montserrat_48 || font == &clock_font) font = &lv_font_montserrat_40;
    int qy = q_scale(y);
    int lh = font->line_height;
    int qw = LV_MAX(8, q_scale(width));
    bool top = (parent == root || parent == lv_layer_top() || parent == lv_scr_act());
    if (top) {
        int cy = qy + lh / 2;
        int dy = abs(cy - 180);
        const double r = 175.0;
        int maxw = (dy >= (int)r - 2) ? 64 : (int)(2.0 * sqrt(r * r - (double)dy * dy) - 8.0);
        if (maxw < 24) maxw = 24;
        int orig_cx = q_scale(x) + qw / 2;
        if (qw > maxw) qw = maxw;
        int qx = orig_cx - qw / 2;
        int lo = 180 - maxw / 2;
        int hi = lo + maxw - qw;
        if (qx < lo) qx = lo;
        if (qx > hi) qx = hi;
        lv_obj_set_pos(object, qx, qy);
    } else {
        int qx = q_scale(x);
        lv_obj_set_pos(object, qx, qy);
    }
    lv_obj_set_width(object, qw);
    lv_obj_set_style_text_font(object, font, 0);
    lv_obj_set_style_text_color(object, lv_color_hex(color), 0);
    lv_label_set_long_mode(object, LV_LABEL_LONG_DOT);
    lv_label_set_text(object, text);
    return object;
}

static lv_obj_t *centered_label(lv_obj_t *parent, int y, int width, const lv_font_t *font,
                                uint32_t color, const char *text)
{
    lv_obj_t *object = label(parent, 0, y, width, font, color, text);
    lv_obj_align(object, LV_ALIGN_TOP_MID, 0, q_scale(y));
    lv_obj_set_style_text_align(object, LV_TEXT_ALIGN_CENTER, 0);
    return object;
}

static void set_text(lv_obj_t *object, const char *text)
{
    if (strcmp(lv_label_get_text(object), text) != 0) lv_label_set_text(object, text);
}

static void set_color(lv_obj_t *object, uint32_t color)
{
    lv_color_t rgb = lv_color_hex(color);
    if (!q_color_eq(lv_obj_get_style_text_color(object, 0), rgb)) {
        lv_obj_set_style_text_color(object, rgb, 0);
    }
}

static void visible(lv_obj_t *object, bool show)
{
    if (show) lv_obj_clear_flag(object, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(object, LV_OBJ_FLAG_HIDDEN);
}

static lv_obj_t *box(lv_obj_t *parent, int x, int y, int width, int height, uint32_t color, int radius)
{
    lv_obj_t *object = lv_obj_create(parent);
    lv_obj_remove_style_all(object);
    lv_obj_clear_flag(object, LV_OBJ_FLAG_SCROLLABLE);
    q_place(object, x, y, width, height);
    lv_obj_set_style_bg_color(object, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(object, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(object, radius, 0);
    return object;
}

static lv_obj_t *sized_button(int x, int y, int width, int height, const char *text, uint32_t color,
                             lv_event_cb_t event, void *data)
{
    lv_obj_t *object = box(root, x, y, width, height, CARD, 15);
    lv_obj_set_style_bg_color(object, lv_color_hex(0x1b3037), LV_STATE_PRESSED);
    lv_obj_t *caption = label(object, 0, 0, width, &stock_font, color, text);
    lv_obj_set_style_text_align(caption, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(caption);
    lv_obj_add_event_cb(object, event, LV_EVENT_CLICKED, data);
    return object;
}

static lv_obj_t *button(int x, int y, int width, const char *text, uint32_t color,
                        lv_event_cb_t event, void *data)
{
    return sized_button(x, y, width, 46, text, color, event, data);
}

static uint32_t price_color(const char *pct)
{
    if (!pct[0] || strtod(pct, NULL) == 0) return MUTED;
    return pct[0] == '-' ? FALL : RISE;
}

static void render(Page destination);
static void update_screen(lv_timer_t *timer);

static void open_page(lv_event_t *event)
{
    Page target = (Page)(intptr_t)lv_event_get_user_data(event);
    if (target == MANAGE_PAGE && page == WATCHLIST) manage_scroll = 0;
    if (target == LOOKUP_PAGE) {
        lookup_return = page;
        input_code[0] = 0;
        input_market = 0;
        if (page == MANAGE_PAGE) manage_scroll = lv_obj_get_scroll_y(manage_list);
    }
    if (target == NEWS_PAGE) {
        if (page != ARTICLE_PAGE) news_offset = 0;
        market_request_news(selected);
    }
    if (target == OVERVIEW) ESP_LOGI("stock-screen", "Opened three-stock K-line view");
    render(target);
}

static void pull_settings(lv_event_t *event)
{
    lv_indev_t *input = lv_event_get_param(event);
    if (lv_indev_get_gesture_dir(input) != LV_DIR_BOTTOM) return;
    lv_indev_wait_release(input);
    settings_return = page;
    ESP_LOGI("stock-screen", "Opened settings from top edge");
    render(SETTINGS_PAGE);
}

static void swipe_screen(lv_event_t *event)
{
    if (page != WATCHLIST && page != OVERVIEW && page != OVERVIEW_PICKER && page != QUOTE &&
        page != MANAGE_PAGE && page != EDIT_PAGE && page != REMOVE_PAGE && page != LOOKUP_PAGE) return;
    lv_indev_t *input = lv_event_get_param(event);
    lv_dir_t direction = lv_indev_get_gesture_dir(input);
    if (direction != LV_DIR_LEFT && direction != LV_DIR_RIGHT) return;
    lv_indev_wait_release(input);
    last_turn = lv_tick_get();
    if (page == QUOTE || page == MANAGE_PAGE || page == EDIT_PAGE || page == REMOVE_PAGE || page == LOOKUP_PAGE) {
        if (direction == LV_DIR_RIGHT) {
            if (page == QUOTE) render(quote_return);
            else if (page == LOOKUP_PAGE) render(lookup_return);
            else if (page == EDIT_PAGE) render(MANAGE_PAGE);
            else if (page == REMOVE_PAGE) render(EDIT_PAGE);
            else render(WATCHLIST);
        }
        return;
    }
    if (page == OVERVIEW) {
        if (direction == LV_DIR_RIGHT) {
            ESP_LOGI("stock-screen", "Left three-stock K-line view by swipe");
            render(WATCHLIST);
        }
        return;
    }
    unsigned *list_page = page == OVERVIEW_PICKER ? &picker_page : &watch_page;
    if (direction == LV_DIR_LEFT) ++*list_page;
    else if (*list_page > 0) --*list_page;
    rendered_revision = UINT32_MAX;
    update_screen(NULL);
}

static void open_stock(lv_event_t *event)
{
    const char *symbol = lv_event_get_user_data(event);
    if (!symbol[0]) return;
    usage_view(symbol);
    strcpy(selected, symbol);
    temporary_selection = false;
    quote_return = page == OVERVIEW ? OVERVIEW : WATCHLIST;
    cn_period = CHART_MINUTE;
    render(QUOTE);
}

static void open_lookup(const char *symbol)
{
    usage_view(symbol);
    strcpy(selected, symbol);
    temporary_selection = true;
    quote_return = LOOKUP_PAGE;
    cn_period = CHART_MINUTE;
    render(QUOTE);
}

bool screen_request_cn_lookup(const char *code)
{
    char symbol[SYMBOL_SIZE];
    if (strlen(code) != 6 || !normalize_symbol(code, symbol)) return false;
    xSemaphoreTake(app_mutex, portMAX_DELAY);
    strcpy(app.pending_lookup, symbol);
    xSemaphoreGive(app_mutex);
    return true;
}

static void input_key(lv_event_t *event)
{
    const char *key = lv_event_get_user_data(event);
    size_t length = strlen(input_code);
    if (key[0] == '<') {
        if (length) input_code[length - 1] = '\0';
    } else if (length < (input_market == 1 ? SYMBOL_SIZE - 1 : 6)) {
        input_code[length] = key[0];
        input_code[length + 1] = '\0';
    }
    set_text(input_digits, input_code[0] ? input_code : "------");
    set_text(input_hint, input_market == 1 ? "输入美股代码" : "输入 6 位 A 股代码");
}

static void submit_code(lv_event_t *event)
{
    char symbol[SYMBOL_SIZE];
    if (!normalize_symbol(input_code, symbol)) {
        set_text(input_hint, input_market == 1 ? "请检查美股代码" : "请输入有效的 6 位代码");
        return;
    }
    bool wrong_market = input_market == 0 ? strlen(input_code) != 6 || is_us_symbol(symbol) || is_global_symbol(symbol) :
                        input_market == 1 ? !is_us_symbol(symbol) : !is_global_symbol(symbol);
    if (wrong_market) {
        set_text(input_hint, input_market == 1 ? "请检查美股代码" : "请输入有效的 6 位代码");
        return;
    }
    open_lookup(symbol);
}

static void open_global_symbol(lv_event_t *event)
{
    char symbol[SYMBOL_SIZE];
    const char *code = lv_event_get_user_data(event);
    if (normalize_symbol(code, symbol)) open_lookup(symbol);
}

static void show_notice(const char *message, uint32_t duration)
{
    if (message) set_text(notice_label, message);
    visible(notice_box, message != NULL);
    notice_started = lv_tick_get();
    notice_duration = duration;
}

static void open_overview_picker(lv_event_t *event)
{
    picker_page = 0;
    picker_count = 0;
    memset(picker_selection, 0, sizeof(picker_selection));
    xSemaphoreTake(app_mutex, portMAX_DELAY);
    for (size_t slot = 0; slot < OVERVIEW_COUNT; ++slot) {
        int index = overview_watch_index(slot);
        if (index >= 0) strcpy(picker_selection[picker_count++], app.settings.symbols[index]);
    }
    xSemaphoreGive(app_mutex);
    render(OVERVIEW_PICKER);
}

static size_t picker_index(const char *symbol)
{
    size_t index = 0;
    while (index < picker_count && strcmp(picker_selection[index], symbol)) ++index;
    return index;
}

static void toggle_picker_stock(lv_event_t *event)
{
    const char *symbol = lv_event_get_user_data(event);
    size_t index = picker_index(symbol);
    if (index < picker_count) {
        --picker_count;
        memmove(picker_selection + index, picker_selection + index + 1,
                (picker_count - index) * sizeof(picker_selection[0]));
        memset(picker_selection[picker_count], 0, sizeof(picker_selection[0]));
    } else if (picker_count < OVERVIEW_COUNT) {
        strcpy(picker_selection[picker_count++], symbol);
    } else {
        show_notice("请先取消一只已选股票", 2000);
        return;
    }
    rendered_revision = UINT32_MAX;
    update_screen(NULL);
}

static void save_overview_picker(lv_event_t *event)
{
    if (!picker_count) {
        show_notice("请至少选择一只股票", 2000);
        return;
    }
    esp_err_t result = overview_save(picker_selection);
    if (result == ESP_ERR_NOT_FOUND) {
        open_overview_picker(NULL);
        show_notice("自选已更新，请重新选择", 2500);
    } else if (result != ESP_OK) {
        show_notice("保存失败，请重试", 2500);
    } else {
        render(OVERVIEW);
    }
}

static void update_voice_notice(uint32_t revision, VoiceState state, bool connected)
{
    if (revision == displayed_voice_revision) return;
    displayed_voice_revision = revision;
    switch (state) {
        case VOICE_IDLE: show_notice(NULL, 0); break;
        case VOICE_LISTENING: show_notice("请说股票代码", 0); break;
        case VOICE_RECOGNIZING: show_notice("小七正在识别", 0); break;
        case VOICE_UNCLEAR: show_notice("没听清，请再说一次", 3000); break;
        case VOICE_ERROR: show_notice("语音暂不可用", 3000); break;
        case VOICE_UNPAIRED: show_notice(connected ? "请完成配对并对时" : "请先连接 Wi-Fi", 3000); break;
    }
}

static void pin_stock(lv_event_t *event)
{
    esp_err_t result = watchlist_edit(selected, can_add ? WATCH_ADD : WATCH_PIN);
    if (result == ESP_OK) {
        watch_page = 0;
        bool added = can_add;
        if (added && lookup_return == MANAGE_PAGE) {
            manage_scroll = WATCH_LIMIT * 72;
            render(MANAGE_PAGE);
        } else update_screen(NULL);
        show_notice(added ? "已加入自选" : "已置顶到自选", 1600);
    } else if (result == ESP_ERR_INVALID_SIZE) show_notice("自选已满，请先移除一只", 2400);
    else if (result == ESP_ERR_NOT_FOUND) show_notice("暂未获取报价，请检查代码", 2000);
    else show_notice("保存失败，请重试", 1800);
}

static void toggle_cn_period(lv_event_t *event)
{
    cn_period = cn_period == CHART_MINUTE ? CHART_DAILY : CHART_MINUTE;
    market_chart_select(selected, cn_period);
    update_screen(NULL);
}

static void plot_line(lv_draw_ctx_t *layer, int x, int y, int end_x, int end_y, uint32_t color, int width)
{
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    lv_point_t p1 = {(lv_coord_t)x, (lv_coord_t)y};
    lv_point_t p2 = {(lv_coord_t)end_x, (lv_coord_t)end_y};
    line.color = lv_color_hex(color);
    line.width = width;
    lv_draw_line(layer, &line, &p1, &p2);
}

static unsigned chart_visible_start(const Chart *chart)
{
    return chart->count > RECENT_CANDLES ? chart->count - RECENT_CANDLES : 0;
}

static void chart_range(const Chart *chart, double *low, double *high)
{
    unsigned start = chart_visible_start(chart);
    *low = chart->candles[start].low;
    *high = chart->candles[start].high;
    for (unsigned i = start + 1; i < chart->count; ++i) {
        Candle candle = chart->candles[i];
        if (candle.low < *low) *low = candle.low;
        if (candle.high > *high) *high = candle.high;
    }
    double padding = (*high - *low) * .06 + .005;
    *low -= padding;
    *high += padding;
}

static void candle_body_span(const Candle *bar, double low, double scale, int bottom, bool compact,
                             int *open_y, int *close_y)
{
    int open = bottom - (int)((bar->open - low) * scale + .5);
    int close = bottom - (int)((bar->close - low) * scale + .5);
    if (bar->open == bar->close) {
        // Keep a zero-body candle thin instead of inflating a genuine doji.
        *open_y = open - 1;
        *close_y = open + 1;
        return;
    }
    int min_span = compact ? 3 : 4;
    if (abs(open - close) < min_span) {
        // Preserve small but real bodies which would otherwise disappear during pixel rounding.
        int center = (open + close) / 2;
        if (bar->close > bar->open) {
            close = center - min_span / 2;
            open = close + min_span;
        } else {
            open = center - min_span / 2;
            close = open + min_span;
        }
    }
    *open_y = open;
    *close_y = close;
}

static void draw_candles(lv_event_t *event)
{
    const Chart *chart = lv_event_get_user_data(event);
    lv_area_t area;
    lv_obj_get_coords(lv_event_get_target(event), &area);
    lv_draw_ctx_t *layer = lv_event_get_draw_ctx(event);
    if (!layer) return;
    bool compact = lv_area_get_height(&area) < 90;
    int inset = compact ? 5 : 10;
    int top = area.y1 + inset, bottom = area.y2 - inset;
    int left = area.x1 + 10, right = area.x2 - 10;
    for (int i = 0; i <= 3; ++i) {
        int y = top + (bottom - top) * i / 3;
        plot_line(layer, left, y, right, y, 0x263940, 1);
    }
    if (!chart->count) return;
    double low, high;
    chart_range(chart, &low, &high);
    unsigned start = chart_visible_start(chart);
    unsigned visible_count = chart->count - start;
    int columns = RECENT_CANDLES;
    int unused = columns - visible_count;
    int span = right - left;
    int body_width = LV_MAX(1, LV_MIN(compact ? 3 : 5, span / columns - 1));
    double scale = (bottom - top) / (high - low);
    bool us = is_us_symbol(chart->symbol) || is_global_symbol(chart->symbol);
    for (unsigned i = start; i < chart->count; ++i) {
        Candle bar = chart->candles[i];
        int column = unused + i - start;
        int x = left + (2 * column + 1) * span / (2 * columns);
        uint32_t color = bar.close == bar.open ? TEXT :
                         ((bar.close > bar.open) == us ? FALL : RISE);
        plot_line(layer, x, bottom - (int)((bar.high - low) * scale), x,
                  bottom - (int)((bar.low - low) * scale), color, 1);
        int open, close;
        candle_body_span(&bar, low, scale, bottom, compact, &open, &close);
        plot_line(layer, x, open, x, close, color, body_width);
    }
}

static void open_article(lv_event_t *event)
{
    size_t index = (size_t)lv_event_get_user_data(event);
    if (index >= news_snapshot->count) return;
    news_offset = lv_obj_get_scroll_y(news_list);
    usage_add(ARTICLES, 1);
    opened_article = news_snapshot->items[index];
    render(ARTICLE_PAGE);
}

static void retry_news(lv_event_t *event)
{
    market_request_news(selected);
    update_screen(NULL);
}

static void update_clock(lv_timer_t *timer)
{
    if (!board_display_on()) return;
    time_t now = time(NULL);
    bool ready = now >= 1735689600;
    now += 8 * 3600;
    struct tm local;
    gmtime_r(&now, &local);
    char text[40] = "--:--";
    if (ready) strftime(text, sizeof(text), "%H:%M", &local);
    if (page == WATCHLIST && home_time) set_text(home_time, text);
    if (!clock_visible) return;
    set_text(clock_time, text);
    if (ready) strftime(text, sizeof(text), "%Y-%m-%d", &local);
    else strcpy(text, "正在对时");
    set_text(clock_date, text);
}

void screen_clock(bool show)
{
    if (!clock_panel) return;
    clock_visible = show;
    if (show) update_clock(NULL);
    visible(clock_panel, show);
    last_turn = lv_tick_get();
}


/* Exact 360x360 layout helpers for hand-tuned primary pages. */
static lv_obj_t *r_label(lv_obj_t *parent, int x, int y, int w, const lv_font_t *font, uint32_t color, const char *text)
{
    lv_obj_t *o = lv_label_create(parent);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_width(o, w);
    lv_obj_set_style_text_font(o, font, 0);
    lv_obj_set_style_text_color(o, lv_color_hex(color), 0);
    lv_label_set_long_mode(o, LV_LABEL_LONG_DOT);
    lv_label_set_text(o, text);
    return o;
}

static lv_obj_t *r_centered(lv_obj_t *parent, int y, int w, const lv_font_t *font, uint32_t color, const char *text)
{
    lv_obj_t *o = r_label(parent, (360 - w) / 2, y, w, font, color, text);
    lv_obj_set_style_text_align(o, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(o, LV_ALIGN_TOP_MID, 0, y);
    return o;
}

static lv_obj_t *r_box(lv_obj_t *parent, int x, int y, int w, int h, uint32_t color, int radius)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(o, radius, 0);
    return o;
}

static lv_obj_t *r_button(int x, int y, int w, int h, const char *text, uint32_t color, lv_event_cb_t cb, void *data)
{
    lv_obj_t *b = r_box(root, x, y, w, h, 0x1b3037, 14);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x284a53), LV_STATE_PRESSED);
    lv_obj_t *cap = r_label(b, 0, 0, w, &stock_font, color, text);
    lv_obj_set_style_text_align(cap, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(cap);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, data);
    return b;
}

static void set_name_title(const char *name, const char *code)
{
    char line[112];
    snprintf(line, sizeof(line), "%s%s%s", name, (code && code[0]) ? " · " : "", code ? code : "");
    lv_point_t ts;
    lv_txt_get_size(&ts, line, &stock_font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    if (ts.x > lv_obj_get_width(title) - 4) snprintf(line, sizeof(line), "%s", name);
    set_text(title, line);
}

static void build_watchlist(bool picking)
{
    rows = app.settings.compact ? 4 : rows == 4 ? 4 : 3;
    title = r_centered(root, 18, 180, &stock_font, TEXT, picking ? "选择三股" : "自选行情");
    status = r_centered(root, 44, 250, &stock_font, MUTED, "");
    home_time = r_label(root, 0, 0, 10, &lv_font_montserrat_14, MUTED, "");
    battery_label = r_label(root, 0, 0, 10, &lv_font_montserrat_14, MINT, "");
    visible(home_time, false);
    visible(battery_label, false);

    for (size_t i = 0; i < ROWS_PER_PAGE; ++i) {
        bool built = i < (size_t)rows;
        int cy = rows == 3 ? (80 + (int)i * 66) : (76 + (int)i * 52);
        int ch = rows == 3 ? 62 : 46;
        lv_obj_t *row = r_box(root, 48, cy, 264, ch, BG, 10);
        row_box[i] = row;
        lv_obj_add_event_cb(row, picking ? toggle_picker_stock : open_stock, LV_EVENT_CLICKED, row_symbol[i]);
        if (rows == 3) {
            row_name[i] = r_label(row, 10, 4, 182, &stock_font, TEXT, "");
            row_pct[i] = r_label(row, 194, 7, 60, &lv_font_montserrat_14, MINT, "");
            row_code[i] = r_label(row, 10, 32, 96, &lv_font_montserrat_14, MUTED, "");
            row_price[i] = r_label(row, 108, 29, 146, picking ? &stock_font : &lv_font_montserrat_24, TEXT, "");
        } else {
            row_name[i] = r_label(row, 10, 1, 140, &stock_font, TEXT, "");
            row_code[i] = r_label(row, 10, 24, 132, &lv_font_montserrat_14, MUTED, "");
            row_price[i] = r_label(row, 150, 1, 104, picking ? &stock_font : &lv_font_montserrat_20, TEXT, "");
            row_pct[i] = r_label(row, 150, 24, 104, &lv_font_montserrat_14, MINT, "");
        }
        lv_obj_set_style_text_align(row_pct[i], LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_set_style_text_align(row_price[i], LV_TEXT_ALIGN_RIGHT, 0);
        visible(row, built);
    }
    empty = r_centered(root, 158, 260, &stock_font, MUTED, "点下方管理添加股票");
    pagination = r_centered(root, 277, 120, &lv_font_montserrat_14, MUTED, "");

    if (picking) {
        r_button(102, 298, 68, 34, "取消", TEXT, open_page, (void *)(intptr_t)OVERVIEW);
        r_button(190, 298, 68, 34, "保存", MINT, save_overview_picker, NULL);
    } else {
        r_button(100, 298, 46, 34, "查股", MINT, open_page, (void *)(intptr_t)LOOKUP_PAGE);
        r_button(151, 298, 52, 34, "管理", TEXT, open_page, (void *)(intptr_t)MANAGE_PAGE);
        r_button(208, 298, 52, 34, "K线", TEXT, open_page, (void *)(intptr_t)OVERVIEW);
    }
}

static void build_overview(void)
{
    const int width = 304;
    for (size_t i = 0; i < OVERVIEW_COUNT; ++i) {
        OverviewTile *tile = &overview_tiles[i];
        lv_obj_t *card = box(root, (DISPLAY_DIAMETER - width) / 2, 46 + i * 126, width, 122, BG, 8);
        lv_obj_set_style_bg_color(card, lv_color_hex(0x1b3037), LV_STATE_PRESSED);
        lv_obj_add_event_cb(card, open_stock, LV_EVENT_CLICKED, overview_snapshot[i].symbol);
        tile->name = label(card, 12, 4, 112, &stock_font, TEXT, "");
        tile->period = label(card, 128, 4, 44, &stock_font, MUTED, "");
        lv_obj_set_style_text_align(tile->period, LV_TEXT_ALIGN_CENTER, 0);
        tile->price = label(card, width - 12 - OVERVIEW_PRICE_WIDTH, 3, OVERVIEW_PRICE_WIDTH,
                            &lv_font_montserrat_24, TEXT, "");
        lv_obj_set_style_text_align(tile->price, LV_TEXT_ALIGN_RIGHT, 0);
        tile->plot = box(card, 7, 31, width - 14, 86, BG, 8);
        lv_obj_clear_flag(tile->plot, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(tile->plot, draw_candles, LV_EVENT_DRAW_MAIN_END, &overview_snapshot[i]);
        tile->message = centered_label(tile->plot, 30, width - 30, &stock_font, MUTED, "");
    }
    sized_button(180, 422, 106, 34, "选股", MINT, open_overview_picker, NULL);
}

static void open_editor(lv_event_t *event)
{
    manage_scroll = lv_obj_get_scroll_y(manage_list);
    strcpy(editing, lv_event_get_user_data(event));
    render(EDIT_PAGE);
}

static void edit_watch(lv_event_t *event)
{
    WatchAction action = (WatchAction)(intptr_t)lv_event_get_user_data(event);
    esp_err_t result = watchlist_edit(editing, action);
    if (result != ESP_OK) {
        render(MANAGE_PAGE);
        show_notice(result == ESP_ERR_NOT_FOUND ? "自选已变更" : "保存失败，请重试", 1800);
        return;
    }
    watch_page = 0;
    if (action == WATCH_PIN) manage_scroll = 0;
    if (action == WATCH_REMOVE || action == WATCH_PIN) render(MANAGE_PAGE);
    else render(EDIT_PAGE);
}

static void build_editor(bool removing)
{
    xSemaphoreTake(app_mutex, portMAX_DELAY);
    rendered_settings = app.settings_revision;
    unsigned count = app.settings.count, index = 0;
    while (index < count && strcmp(editing, app.settings.symbols[index])) ++index;
    xSemaphoreGive(app_mutex);
    if (index == count) {
        centered_label(root, 184, 280, &stock_font, MUTED, "该股票已移除");
        button(177, 274, 112, "返回", TEXT, open_page, (void *)(intptr_t)MANAGE_PAGE);
        return;
    }
    char position[40];
    snprintf(position, sizeof(position), "第 %u 位 / 共 %u 只", index + 1, count);
    centered_label(root, 73, 310, &lv_font_montserrat_24, MINT, symbol_display(editing));
    if (removing) {
        centered_label(root, 175, 340, &stock_font, TEXT, "确认从自选中移除？");
        button(100, 270, 126, "取消", TEXT, open_page, (void *)(intptr_t)EDIT_PAGE);
        button(240, 270, 126, "确认移除", WARN, edit_watch, (void *)(intptr_t)WATCH_REMOVE);
        return;
    }
    centered_label(root, 115, 310, &stock_font, MUTED, position);
    button(96, 170, 130, "上移", index ? TEXT : MUTED, edit_watch, (void *)(intptr_t)WATCH_UP);
    button(240, 170, 130, "下移", index + 1 < count ? TEXT : MUTED, edit_watch, (void *)(intptr_t)WATCH_DOWN);
    button(96, 233, 130, index ? "置顶" : "已置顶", MINT, edit_watch, (void *)(intptr_t)WATCH_PIN);
    button(240, 233, 130, "移除", WARN, open_page, (void *)(intptr_t)REMOVE_PAGE);
    button(167, 328, 132, "完成", TEXT, open_page, (void *)(intptr_t)MANAGE_PAGE);
    manage_scroll = index > 1 ? (index - 1) * 72 : 0;
}

static void build_management(void)
{
    xSemaphoreTake(app_mutex, portMAX_DELAY);
    unsigned count = app.settings.count;
    rendered_settings = app.settings_revision;
    memcpy(managed, app.settings.symbols, sizeof(managed));
    for (unsigned i = 0; i < count; ++i) strcpy(managed_names[i], app.quotes[i].name);
    xSemaphoreGive(app_mutex);
    char header[48];
    snprintf(header, sizeof(header), "自选管理  %u / %u", count, WATCH_LIMIT);
    centered_label(root, 44, 254, &stock_font, TEXT, header);
    manage_list = box(root, 65, 88, 336, 260, BG, 0);
    lv_obj_add_flag(manage_list, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_SCROLL_MOMENTUM);
    lv_obj_set_scroll_dir(manage_list, LV_DIR_VER);
    if (!count) centered_label(manage_list, 103, 310, &stock_font, MUTED, "点下方添加股票");
    for (unsigned i = 0; i < count; ++i) {
        lv_obj_t *row = box(manage_list, 0, i * 72, 328, 65, CARD, 12);
        lv_obj_add_event_cb(row, open_editor, LV_EVENT_CLICKED, managed[i]);
        char text[40];
        bool us = is_us_symbol(managed[i]);
        bool global = is_global_symbol(managed[i]);
        snprintf(text, sizeof(text), "%02u   %s", i + 1, symbol_display(managed[i]));
        label(row, 14, 7, 235, &lv_font_montserrat_20, TEXT, text);
        const char *name = managed_names[i][0] ? managed_names[i] : global ? "黄金外汇" : us ? "美股" : "A 股";
        label(row, 14, 34, 228, &stock_font, MUTED, name);
        label(row, 262, 20, 60, &stock_font, MINT, "编辑");
    }
    lv_obj_update_layout(manage_list);
    int32_t bottom = lv_obj_get_scroll_bottom(manage_list);
    lv_obj_scroll_to_y(manage_list, LV_CLAMP(0, manage_scroll, LV_MAX(0, bottom)), LV_ANIM_OFF);
    button(115, 370, 112, "返回", TEXT, open_page, (void *)(intptr_t)WATCHLIST);
    button(239, 370, 112, "添加股票", MINT, open_page, (void *)(intptr_t)LOOKUP_PAGE);
}

static void choose_market(lv_event_t *event)
{
    unsigned market = (unsigned)(intptr_t)lv_event_get_user_data(event);
    if (market == input_market) return;
    input_market = market;
    input_code[0] = 0;
    render(LOOKUP_PAGE);
}

static void build_lookup(void)
{
    button(63, 32, 112, "A 股", input_market == 0 ? MINT : MUTED, choose_market, NULL);
    button(177, 32, 112, "美股", input_market == 1 ? MINT : MUTED, choose_market, (void *)1);
    button(291, 32, 112, "黄金外汇", input_market == 2 ? MINT : MUTED, choose_market, (void *)2);
    input_digits = centered_label(root, 82, 300, &lv_font_montserrat_24, MINT,
                                  input_market == 2 ? "GOLD / FX" : input_code[0] ? input_code : "------");
    input_hint = centered_label(root, 111, 340, &stock_font, MUTED,
                                input_market == 2 ? "选择黄金或主要货币对" : input_market == 1 ? "输入美股代码" : "输入 6 位 A 股代码");
    if (input_market == 2) {
        static const char *const symbols[] = {"XAUUSD", "EURUSD", "GBPUSD", "USDJPY",
                                              "AUDUSD", "USDCHF", "USDCAD", "USDCNH"};
        for (size_t i = 0; i < sizeof(symbols) / sizeof(symbols[0]); ++i) {
            button(85 + (i % 2) * 160, 137 + (i / 2) * 53, 136, symbols[i],
                   i == 0 ? MINT : TEXT, open_global_symbol, (void *)symbols[i]);
        }
        button(177, 363, 112, "返回", TEXT, open_page, (void *)(intptr_t)lookup_return);
        return;
    }
    if (input_market == 1) {
        static const char letters[][2] = {"A","B","C","D","E","F","G","H","I","J","K","L","M","N",
                                         "O","P","Q","R","S","T","U","V","W","X","Y","Z",".","<"};
        for (unsigned i = 0; i < 28; ++i) {
            sized_button(54 + i % 7 * 52, 143 + i / 7 * 51, 46, 46, letters[i],
                         i == 27 ? MINT : TEXT, input_key, (void *)letters[i]);
        }
        button(115, 363, 112, "返回", TEXT, open_page, (void *)(intptr_t)lookup_return);
        button(239, 363, 112, "查询", MINT, submit_code, NULL);
        return;
    }
    static const char *const digits[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9"};
    for (size_t i = 0; i < 9; ++i) {
        button(92 + (i % 3) * 97, 137 + (i / 3) * 53, 88, digits[i], TEXT, input_key, (void *)digits[i]);
    }
    button(92, 296, 88, "删除", MUTED, input_key, "<");
    button(189, 296, 88, "0", TEXT, input_key, "0");
    button(286, 296, 88, "查询", MINT, submit_code, NULL);
    sized_button((DISPLAY_DIAMETER - ACTION_WIDTH) / 2, ACTION_Y, ACTION_WIDTH, ACTION_HEIGHT,
                 "返回", TEXT, open_page, (void *)(intptr_t)lookup_return);
}

static void build_quote(bool us)
{
    bool global = is_global_symbol(selected);
    title = r_centered(root, 22, 232, us && !global ? &lv_font_montserrat_24 : &stock_font, TEXT, symbol_display(selected));
    price = r_centered(root, 48, 280, &lv_font_montserrat_40, TEXT, "--");
    change = r_centered(root, 96, 304, &stock_font, MINT, "1 分钟 K 线");
    chart_top = r_label(root, 50, 120, 260, &lv_font_montserrat_14, MUTED, "");
    lv_obj_set_style_text_align(chart_top, LV_TEXT_ALIGN_RIGHT, 0);
    plot = r_box(root, 40, 146, 280, 112, BG, 8);
    lv_obj_add_event_cb(plot, draw_candles, LV_EVENT_DRAW_MAIN_END, chart_snapshot);
    chart_bottom = r_label(root, 50, 260, 260, &lv_font_montserrat_14, MUTED, "");
    visible(chart_bottom, false); /* 360 屏优先保证状态行与底部按钮不重叠，日期区间保留在数据对象中 */
    status = r_centered(root, 271, 268, &stock_font, MUTED, "");
    period_button = NULL;
    pin_button = NULL;
    if (us && !global) {
        r_button(104, 298, 72, 34, "新闻", TEXT, open_page, (void *)(intptr_t)NEWS_PAGE);
        pin_button = lv_obj_get_child(r_button(184, 298, 72, 34, "置顶", MINT, pin_stock, NULL), 0);
    } else {
        lv_obj_t *period = r_button(100, 298, 52, 34, "日线", MINT, toggle_cn_period, NULL);
        period_button = lv_obj_get_child(period, 0);
        r_button(158, 298, 48, 34, "新闻", TEXT, open_page, (void *)(intptr_t)NEWS_PAGE);
        pin_button = lv_obj_get_child(r_button(212, 298, 48, 34, "置顶", MINT, pin_stock, NULL), 0);
    }
}

static void build_news(void)
{
    title = centered_label(root, 42, 246, &stock_font, MINT, "");
    news_list = box(root, 61, 83, 344, 285, BG, 0);
    lv_obj_add_flag(news_list, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_SCROLL_MOMENTUM);
    lv_obj_set_scroll_dir(news_list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(news_list, LV_SCROLLBAR_MODE_ACTIVE);
    for (size_t i = 0; i < NEWS_LIMIT; ++i) {
        lv_obj_t *card = box(news_list, 0, 96 * i, 338, 90, CARD, 12);
        lv_obj_set_style_bg_color(card, lv_color_hex(0x1b3037), LV_STATE_PRESSED);
        lv_obj_add_event_cb(card, open_article, LV_EVENT_CLICKED, (void *)i);
        news_box[i] = card;
        news_title[i] = label(card, 13, 6, 312, &stock_font, TEXT, "");
        lv_obj_set_height(news_title[i], q_scale(48));
        news_meta[i] = label(card, 13, 59, 312, &stock_font, MUTED, "");
        lv_obj_set_height(news_meta[i], q_scale(24));
    }
    status = centered_label(root, 179, 320, &stock_font, MUTED, "");
    lv_label_set_long_mode(status, LV_LABEL_LONG_WRAP);
    button(177, 381, 112, "返回", TEXT, open_page, (void *)(intptr_t)QUOTE);
    news_retry = button(190, 252, 86, "重试", MINT, retry_news, NULL);
}

static void build_article(void)
{
    centered_label(root, 36, 180, &stock_font, MINT, "新闻摘要");
    lv_obj_t *story = box(root, 70, 95, 326, 273, CARD, 18);
    lv_obj_add_flag(story, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(story, LV_DIR_VER);
    lv_obj_t *headline = label(story, 16, 12, 294, &stock_font, TEXT, opened_article.title);
    lv_label_set_long_mode(headline, LV_LABEL_LONG_WRAP);
    lv_obj_update_layout(headline);
    int y = 19 + lv_obj_get_height(headline);
    label(story, 16, y, 294, &stock_font, MUTED, opened_article.source);
    label(story, 16, y + 27, 294, &lv_font_montserrat_20, MUTED, opened_article.date);
    lv_obj_t *summary = label(story, 16, y + 64, 294, &stock_font, TEXT,
                              opened_article.summary[0] ? opened_article.summary : "这条新闻暂无摘要");
    lv_label_set_long_mode(summary, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_line_space(summary, 7, 0);
    button(184, 381, 98, "返回", TEXT, open_page, (void *)(intptr_t)NEWS_PAGE);
}

static NearbyWifi wifi_rows[NEARBY_LIMIT], chosen_wifi;
static Page wifi_return = WATCHLIST;
static bool offered_setup, reveal_password;
static char wifi_password[65];
static unsigned keyboard_mode;
static lv_obj_t *password_field, *wifi_list;
static NetworkState displayed_network;

static void start_search(lv_event_t *event)
{
    if (!network_search()) {
        show_notice("设备忙，请稍后重试", 1800);
        return;
    }
    if (page == SETTINGS_PAGE) wifi_return = SETTINGS_PAGE;
    render(WIFI_LIST);
}

static void connect_wifi(lv_event_t *event)
{
    if (!chosen_wifi.open && strlen(wifi_password) < 8) {
        show_notice("密码至少需要 8 位", 1800);
        return;
    }
    if (!network_join(chosen_wifi.name, wifi_password)) {
        show_notice("设备忙，请稍后重试", 1800);
        return;
    }
    render(WIFI_PROGRESS);
}

static void pick_wifi(lv_event_t *event)
{
    chosen_wifi = *(NearbyWifi *)lv_event_get_user_data(event);
    keyboard_mode = 0;
    reveal_password = false;
    if (chosen_wifi.open) connect_wifi(NULL);
    else render(WIFI_PASSWORD);
}

static void build_wifi_list(void)
{
    centered_label(root, 35, 230, &stock_font, TEXT, "选择 Wi-Fi");
    xSemaphoreTake(app_mutex, portMAX_DELAY);
    bool hotspot = app.ap_active && !app.ip[0];
    char connected[33] = {0};
    if (app.ip[0]) strcpy(connected, app.settings.ssid);
    xSemaphoreGive(app_mutex);
    char line[64] = "附近的 2.4 GHz 网络";
    if (*connected) snprintf(line, sizeof(line), "已连接  %s", connected);
    centered_label(root, 66, 300, &stock_font, MINT, line);
    wifi_list = box(root, 60, 103, 346, 244, BG, 0);
    lv_obj_add_flag(wifi_list, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_SCROLL_MOMENTUM);
    lv_obj_set_scroll_dir(wifi_list, LV_DIR_VER);
    centered_label(wifi_list, 102, 305, &stock_font, MUTED, "正在搜索附近网络");
    displayed_network = NET_SEARCH;
    button(hotspot ? 90 : 115, 361, hotspot ? 80 : 112, "返回", TEXT, open_page, (void *)(intptr_t)wifi_return);
    if (hotspot) button(177, 361, 112, "手机配网", TEXT, open_page, (void *)(intptr_t)JOIN_WIFI);
    button(hotspot ? 296 : 239, 361, hotspot ? 80 : 112, "刷新", MINT, start_search, NULL);
}

static void show_wifi_rows(void)
{
    unsigned count = 0;
    NetworkState state = network_snapshot(wifi_rows, &count);
    if (state == displayed_network) return;
    displayed_network = state;
    lv_obj_clean(wifi_list);
    if (!count) {
        centered_label(wifi_list, 102, 320, &stock_font, WARN,
            state == NET_SCAN_ERROR ? "搜索失败，请刷新" : "未发现网络，请刷新");
    }
    for (unsigned i = 0; i < count; ++i) {
        NearbyWifi *ap = &wifi_rows[i];
        lv_obj_t *row = box(wifi_list, 0, 62 * i, 338, 56, CARD, 14);
        lv_obj_add_event_cb(row, pick_wifi, LV_EVENT_CLICKED, ap);
        label(row, 12, 15, 218, &stock_font, TEXT, ap->name);
        label(row, 234, 15, 58, &stock_font, MUTED, ap->open ? "开放" : "加密");
        for (int j = 0; j < 3; ++j) {
            int height = 8 + j * 7;
            lv_obj_t *bar = box(row, 296 + 10 * j, 38 - height, 7, height,
                j == 0 || ap->signal >= -90 + 15 * j ? MINT : 0x34454b, 2);
            lv_obj_clear_flag(bar, LV_OBJ_FLAG_CLICKABLE);
        }
    }
}

static void show_password(void)
{
    size_t length = strlen(wifi_password);
    const char *tail = wifi_password + (length > 12 ? length - 12 : 0);
    char hidden[13] = {0};
    memset(hidden, '*', strlen(tail));
    set_text(password_field, !length ? "输入密码" : reveal_password ? tail : hidden);
}

enum { KEY_DELETE = 128, KEY_REVEAL, KEY_MODE };
static void password_key(lv_event_t *event)
{
    int key = (intptr_t)lv_event_get_user_data(event);
    size_t length = strlen(wifi_password);
    if (key >= KEY_MODE) {
        keyboard_mode = key - KEY_MODE;
        render(WIFI_PASSWORD);
        return;
    }
    if (key == KEY_REVEAL) {
        reveal_password = !reveal_password;
        lv_obj_t *button = lv_event_get_target(event);
        set_text(lv_obj_get_child(button, 0), reveal_password ? "隐藏" : "显示");
    } else if (key == KEY_DELETE) {
        if (length) wifi_password[length - 1] = 0;
    } else if (length < 64) {
        wifi_password[length] = key;
        wifi_password[length + 1] = 0;
    } else show_notice("最多输入 64 位", 1500);
    show_password();
}

static void build_password(void)
{
    static const char *keys[][3] = {
        {"qwertyuiop", "asdfghjkl", "zxcvbnm"},
        {"QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"},
        {"1234567890", "!@#$%^&*()", "-_=+.,?/"},
        {"[]{}<>|~", "\\:;\"'`", "!@#$%&*"}
    };
    static const char *modes[] = {"abc", "ABC", "123", "符号"};
    centered_label(root, 34, 224, &stock_font, TEXT, chosen_wifi.name);
    password_field = label(root, 85, 86, 212, &stock_font, TEXT, "");
    lv_obj_set_style_text_align(password_field, LV_TEXT_ALIGN_CENTER, 0);
    show_password();
    button(301, 74, 82, reveal_password ? "隐藏" : "显示", MINT, password_key, (void *)KEY_REVEAL);
    for (int row = 0; row < 3; ++row) {
        const char *chars = keys[keyboard_mode][row];
        int count = strlen(chars);
        int pitch = LV_MIN(55, (row == 0 ? 400 : 420) / count);
        int left = (466 - count * pitch) / 2;
        for (int i = 0; i < count; ++i) {
            char text[2] = {chars[i], 0};
            lv_obj_t *key = sized_button(left + pitch * i + 1, 132 + row * 53, pitch - 2, 49,
                text, TEXT, password_key, (void *)(intptr_t)chars[i]);
            lv_obj_set_style_text_font(lv_obj_get_child(key, 0), &lv_font_montserrat_24, 0);
        }
    }
    for (int i = 0; i < 4; ++i) {
        sized_button(50 + 61 * i, 295, 57, 48, modes[i], i == keyboard_mode ? MINT : TEXT,
                     password_key, (void *)(intptr_t)(KEY_MODE + i));
    }
    sized_button(294, 295, 59, 48, "空格", TEXT, password_key, (void *)(intptr_t)' ');
    sized_button(357, 295, 59, 48, "删除", WARN, password_key, (void *)KEY_DELETE);
    button(115, 361, 112, "返回", TEXT, start_search, NULL);
    button(239, 361, 112, "连接", MINT, connect_wifi, NULL);
}

static void build_wifi_progress(void)
{
    centered_label(root, 118, 336, &stock_font, TEXT, chosen_wifi.name);
    displayed_network = NET_JOINING;
    status = centered_label(root, 203, 410, &stock_font, MINT, "正在连接，请稍候");
}

static void show_wifi_progress(void)
{
    NetworkState state = network_snapshot(NULL, NULL);
    if (state == displayed_network) return;
    displayed_network = state;
    if (state == NET_JOINED) {
        render(WATCHLIST);
        show_notice("Wi-Fi 已连接", 1800);
        return;
    }
    set_text(status, state == NET_SAVE_ERROR ? "保存失败，请重试" : "连接失败，请检查网络或密码");
    button(104, 302, 120, "选网络", TEXT, start_search, NULL);
    if (chosen_wifi.open) button(242, 302, 120, "重试", MINT, connect_wifi, NULL);
    else button(242, 302, 120, "重新输入", MINT, open_page, (void *)(intptr_t)WIFI_PASSWORD);
}

static void build_join(bool web)
{
    char data[96];
    if (web) snprintf(data,sizeof(data),"http://192.168.4.1/#wifi=%s",app.setup_key);
    else snprintf(data,sizeof(data),"WIFI:T:WPA;S:%s;P:%s;;",app.ap_name,app.setup_key);
    centered_label(root, 48, 285, &stock_font, TEXT, web ? "扫码打开配网页" : "扫码连接圆屏热点");
    lv_obj_t *qrbox = box(root, 124, 85, 217, 217, 0xffffff, 0);
    lv_obj_t *qr = lv_qrcode_create(qrbox, (int)(185 * 360 / 466), lv_color_black(), lv_color_white());
    lv_obj_center(qr);
    lv_qrcode_update(qr,data,strlen(data));
    centered_label(root, 311, 320, &lv_font_montserrat_20, MINT, web ? "192.168.4.1" : app.ap_name);
    centered_label(root, 339, 280, &lv_font_montserrat_24, TEXT, app.setup_key);
    button(104, 366, 84, "返回", TEXT, start_search, NULL);
    button(196, 366, 166, web ? "上一步" : "已连接，下一步", MINT, open_page,
           (void *)(intptr_t)(web ? JOIN_WIFI : JOIN_WEB));
}

static lv_obj_t *wake_switch, *volume_slider, *volume_text;

static void brightness_changed(lv_event_t *event)
{
    lv_obj_t *slider = lv_event_get_target(event);
    unsigned level = lv_slider_get_value(slider);
    if (!board_set_brightness(level, lv_event_get_code(event) == LV_EVENT_RELEASED)) {
        level = board_brightness();
        lv_slider_set_value(slider, level, LV_ANIM_OFF);
        show_notice("亮度设置失败", 1600);
    }
    char text[8];
    snprintf(text, sizeof(text), "%u%%", level);
    set_text(lv_event_get_user_data(event), text);
}

static lv_obj_t *settings_slider(int y, int width, int min_value, unsigned value,
                                 lv_event_cb_t callback, lv_obj_t **caption)
{
    char level[8];
    snprintf(level, sizeof(level), "%u%%", value);
    *caption = label(root, 148 + width, y - 6, 66, &lv_font_montserrat_20, MUTED, level);
    lv_obj_t *slider = lv_slider_create(root);
    q_place(slider, 132, y, width, 12);
    lv_obj_set_ext_click_area(slider, 15);
    lv_obj_set_style_bg_color(slider, lv_color_hex(MINT), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider, lv_color_hex(MINT), LV_PART_KNOB);
    lv_slider_set_range(slider, min_value, 100);
    lv_slider_set_value(slider, value, LV_ANIM_OFF);
    lv_obj_add_event_cb(slider, callback, LV_EVENT_VALUE_CHANGED, *caption);
    lv_obj_add_event_cb(slider, callback, LV_EVENT_RELEASED, *caption);
    return slider;
}

static void audio_changed(lv_event_t *event)
{
    unsigned level = lv_slider_get_value(volume_slider);
    bool enabled = lv_obj_has_state(wake_switch, LV_STATE_CHECKED);
    if (lv_event_get_target(event) == wake_switch || lv_event_get_code(event) == LV_EVENT_RELEASED) {
        if (!audio_preferences(level, enabled)) {
            level = speaker_volume();
            lv_slider_set_value(volume_slider, level, LV_ANIM_OFF);
            q_set_state(wake_switch, LV_STATE_CHECKED, opening_enabled());
            show_notice("保存失败", 1800);
        }
    }
    char text[8];
    snprintf(text, sizeof(text), "%u%%", level);
    set_text(volume_text, text);
}

static void preview_opening(lv_event_t *event)
{
    if (!opening_preview()) show_notice(speaker_volume() ? "语音暂不可用" : "请调高音量", 1600);
}

static void build_settings(void)
{
    centered_label(root, 32, 190, &stock_font, TEXT, "系统设置");
    sized_button(113, 73, 240, 50, "Wi-Fi 设置", MINT, start_search, NULL);
    label(root, 64, 145, 100, &stock_font, TEXT, "开盘叫醒");
    label(root, 171, 147, 150, &lv_font_montserrat_20, MUTED, "09:25  12:55");
    wake_switch = lv_switch_create(root);
    q_place(wake_switch, 329, 139, 72, 39);
    lv_obj_set_style_bg_color(wake_switch, lv_color_hex(MINT), LV_PART_INDICATOR | LV_STATE_CHECKED);
    q_set_state(wake_switch, LV_STATE_CHECKED, opening_enabled());
    lv_obj_add_event_cb(wake_switch, audio_changed, LV_EVENT_VALUE_CHANGED, NULL);
    label(root, 64, 204, 54, &stock_font, TEXT, "音量");
    volume_slider = settings_slider(211, 115, 0, speaker_volume(), audio_changed, &volume_text);
    button(331, 194, 70, "试听", MINT, preview_opening, NULL);
    label(root, 64, 261, 54, &stock_font, TEXT, "亮度");
    lv_obj_t *brightness_text;
    settings_slider(268, 183, 5, board_brightness(), brightness_changed, &brightness_text);
    sized_button(86, 306, 140, 50, "系统更新", MINT, open_page, (void *)UPDATE_PAGE);
    sized_button(240, 306, 140, 50, "关于设备", TEXT, open_page, (void *)ABOUT_PAGE);
    button(170, 372, 126, "返回", TEXT, open_page, (void *)(intptr_t)settings_return);
}

static void build_about(void)
{
    uint8_t mac[6];
    char serial[16] = "--";
    if (esp_read_mac(mac, ESP_MAC_WIFI_STA) == ESP_OK) {
        snprintf(serial, sizeof(serial), "%02X%02X%02X%02X%02X%02X",
                 mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    }
    centered_label(root, 39, 224, &stock_font, TEXT, "关于设备");
    centered_label(root, 87, 312, &stock_font, MINT, "小七股票陪伴助手");
    label(root, 79, 137, 110, &stock_font, MUTED, "设备编号");
    label(root, 202, 139, 204, &lv_font_montserrat_20, TEXT, serial);
    label(root, 79, 181, 110, &stock_font, MUTED, "固件版本");
    label(root, 202, 183, 204, &lv_font_montserrat_20, TEXT, esp_app_get_description()->version);
    label(root, 79, 225, 110, &stock_font, MUTED, "Wi-Fi");
    status = label(root, 202, 225, 204, &stock_font, TEXT, "");
    lv_obj_set_height(status, stock_font.line_height);
    lv_label_set_long_mode(status, LV_LABEL_LONG_SCROLL_CIRCULAR);
    sized_button(75, 287, 138, 52, "高级管理", MINT, open_page, (void *)ADMIN_PAGE);
    sized_button(225, 287, 166, 52, "恢复出厂设置", WARN, open_page, (void *)RESET_PAGE);
    button(170, 366, 126, "返回", TEXT, open_page, (void *)SETTINGS_PAGE);
}

static void build_admin(void)
{
    centered_label(root, 50, 226, &stock_font, TEXT, "高级管理");
    status = centered_label(root, 107, 340, &stock_font, MUTED, "");
    setup_note = centered_label(root, 149, 340, &lv_font_montserrat_20, MINT, "");
    setup_address = centered_label(root, 189, 390, &lv_font_montserrat_20, TEXT, "");
    centered_label(root, 245, 180, &stock_font, MUTED, "管理码");
    setup_key = centered_label(root, 282, 300, &lv_font_montserrat_40, TEXT, "");
    button(170, 366, 126, "返回", TEXT, open_page, (void *)ABOUT_PAGE);
}

static void confirm_reset(lv_event_t *event)
{
    esp_err_t result = reset_device();
    show_notice(result == ESP_ERR_INVALID_STATE ? "设备忙，请稍后重试" : "重置失败，请重试", 2200);
}

static void build_reset(void)
{
    centered_label(root, 66, 290, &stock_font, WARN, "恢复出厂设置？");
    centered_label(root, 132, 350, &stock_font, TEXT, "将清除 Wi-Fi、自选股、");
    centered_label(root, 171, 370, &stock_font, TEXT, "语音配对和个人设置");
    centered_label(root, 228, 375, &stock_font, MUTED, "设备将重启并重新配网");
    centered_label(root, 264, 320, &stock_font, WARN, "此操作无法撤销");
    sized_button(95, 318, 120, 54, "取消", TEXT, open_page, (void *)ABOUT_PAGE);
    sized_button(229, 318, 142, 54, "确认清除", RISE, confirm_reset, NULL);
}

static lv_obj_t *update_action;

static void request_firmware(lv_event_t *event)
{
    (void)event;
    show_notice("请用谷仓平台或网页烧录升级", 3000);
    update_screen(NULL);
}

static void build_update(void)
{
    centered_label(root, 48, 285, &stock_font, TEXT, "固件升级");
    centered_label(root, 120, 290, &stock_font, MINT, "小七看盘助手 · 谷仓版");
    centered_label(root, 170, 300, &stock_font, TEXT, "升级请使用谷仓平台");
    centered_label(root, 205, 300, &stock_font, TEXT, "或官方网页/USB 烧录");
    button(134, 275, 198, "返回", MINT, open_page, (void *)(intptr_t)SETTINGS_PAGE);
    update_action = NULL;
    battery_label = NULL;
    status = NULL;
}

static void show_update(void)
{
    (void)update_action;
}

static void render(Page destination)
{
    last_turn = lv_tick_get();
    if (page == WIFI_PASSWORD && destination != WIFI_PASSWORD) {
        explicit_bzero(wifi_password, sizeof(wifi_password));
        reveal_password = false;
    }
    page = destination;
    bool us_quote = page == QUOTE && is_us_symbol(selected);
    bool keep_lookup = temporary_selection && (page == QUOTE || page == NEWS_PAGE || page == ARTICLE_PAGE);
    market_lookup_select(keep_lookup ? selected : "");
    market_chart_select(page == QUOTE ? selected : "", page == QUOTE && !us_quote ? cn_period : CHART_MINUTE);
    market_overview_select(page == OVERVIEW);
    visible(settings_pull, page != SETTINGS_PAGE && page != UPDATE_PAGE && page < WIFI_LIST);
    lv_obj_clean(root);
    switch (page) {
        case WATCHLIST: build_watchlist(false); break;
        case QUOTE: build_quote(us_quote); break;
        case NEWS_PAGE: build_news(); break;
        case ARTICLE_PAGE: build_article(); break;
        case SETTINGS_PAGE: build_settings(); break;
        case ABOUT_PAGE: build_about(); break;
        case ADMIN_PAGE: build_admin(); break;
        case RESET_PAGE: build_reset(); break;
        case UPDATE_PAGE: build_update(); break;
        case WIFI_LIST: build_wifi_list(); break;
        case WIFI_PASSWORD: build_password(); break;
        case WIFI_PROGRESS: build_wifi_progress(); break;
        case JOIN_WIFI: case JOIN_WEB: build_join(page == JOIN_WEB); break;
        case MANAGE_PAGE: build_management(); break;
        case EDIT_PAGE: build_editor(false); break;
        case REMOVE_PAGE: build_editor(true); break;
        case LOOKUP_PAGE: build_lookup(); break;
        case OVERVIEW: usage_add(OVERVIEWS, 1); build_overview(); break;
        case OVERVIEW_PICKER: build_watchlist(true); break;
    }
    rendered_revision = UINT32_MAX;
    update_screen(NULL);
}

static void update_watchlist(const char *ip, bool ap_active, size_t count, bool has_cached_quotes,
                             const Quote *quotes, const char symbols[][SYMBOL_SIZE])
{
    bool picking = page == OVERVIEW_PICKER;
    unsigned list_page = picking ? picker_page : watch_page;
    unsigned pages = (count + rows - 1) / rows;
    char line[80];
    if (picking) {
        snprintf(line, sizeof(line), "已选 %u / %u", (unsigned)picker_count, OVERVIEW_COUNT);
    } else {
        snprintf(line, sizeof(line), "%s",
                 !ip[0] ? (ap_active ? "待配网" : "连接中") : !clock_ready ? "正在对时" :
                 has_cached_quotes ? "含缓存行情" : "");
        UpdateInfo update = update_status();
        if (ip[0] && update.state == FW_AVAILABLE) strcpy(line, update.restore ? "下拉查看恢复任务" : "有新版本 · 下拉更新");
    }
    set_text(status, line);
    visible(empty, count == 0);
    for (size_t i = 0; i < rows; ++i) {
        size_t index = list_page * rows + i;
        visible(row_box[i], index < count);
        if (index >= count) continue;
        const Quote *quote = &quotes[i];
        strcpy(row_symbol[i], symbols[i]);
        bool us = is_us_symbol(symbols[i]);
        bool global = is_global_symbol(symbols[i]);
        set_text(row_code[i], us ? "USD" : symbol_display(symbols[i]));
        set_text(row_name[i], us ? symbols[i] : global ? symbol_display_name(symbols[i]) : quote->name[0] ? quote->name :
                              picking ? symbol_display(symbols[i]) : quote->stale ? "暂无行情" : "等待行情");
        if (picking) {
            size_t slot = picker_index(symbols[i]);
            bool checked = slot < picker_count;
            snprintf(line, sizeof(line), "已选 %u", (unsigned)slot + 1);
            set_text(row_price[i], checked ? line : "选择");
            set_color(row_price[i], checked ? MINT : MUTED);
            continue;
        }
        set_text(row_price[i], quote->available ? quote->price : "--");
        snprintf(line, sizeof(line), "%s%s", quote->pct[0] ? quote->pct : "--", quote->pct[0] ? "%" : "");
        set_text(row_pct[i], line);
        bool cached = quote->stale || !ip[0];
        set_color(row_price[i], cached ? MUTED : TEXT);
        set_color(row_pct[i], cached ? MUTED : (us || global) && quote->pct[0] ?
                  (quote->pct[0] == '-' ? RISE : FALL) : price_color(quote->pct));
    }
    snprintf(line, sizeof(line), "%u / %u", list_page + 1, pages);
    set_text(pagination, pages > 1 ? line : "");
}

static void update_chart(bool us)
{
    if (!chart_dirty) return;
    char line[96];
    if (!chart_snapshot->count) {
        const char *message = chart_snapshot->status == US_OK ? "暂无 K 线" :
                              chart_snapshot->status == US_ERROR ? "K 线获取失败" : "正在加载 K 线";
        lv_obj_set_style_text_font(chart_top, &stock_font, 0);
        set_text(chart_top, message);
        set_text(chart_bottom, "");
    } else {
        double low, high;
        chart_range(chart_snapshot, &low, &high);
        lv_obj_set_style_text_font(chart_top, &lv_font_montserrat_20, 0);
        bool global = is_global_symbol(chart_snapshot->symbol);
        unsigned decimals = symbol_decimals(chart_snapshot->symbol);
        const char *unit = global ? (!strcmp(chart_snapshot->symbol, "fxXAUUSD") ? "USD" : "FX") : us ? "USD" : "CNY";
        snprintf(line, sizeof(line), "%.*f %s", decimals, high, unit);
        set_text(chart_top, line);
        bool daily = chart_snapshot->displayed_period == CHART_DAILY;
        unsigned visible_start = chart_visible_start(chart_snapshot);
        time_t from = chart_snapshot->candles[visible_start].minute * 60;
        time_t to = chart_snapshot->candles[chart_snapshot->count - 1].minute * 60;
        struct tm tm_value;
        char start[13], end[13];
        strftime(start, sizeof(start), daily ? "%m-%d" : "%m-%d %H:%M", gmtime_r(&from, &tm_value));
        strftime(end, sizeof(end), daily ? "%m-%d" : "%H:%M", gmtime_r(&to, &tm_value));
        snprintf(line, sizeof(line), "%s-%s%s  %.*f", start, end, us && !global && !daily ? " CST" : "", decimals, low);
        set_text(chart_bottom, line);
    }
    lv_obj_invalidate(plot);
}

static void update_us_quote(const Quote *quote, bool connected, UsStatus us_status, UsStatus global_status)
{
    char line[110];
    bool global = is_global_symbol(selected);
    UsStatus quote_status = global ? global_status : us_status;
    if (global) {
        set_name_title(symbol_display_name(selected), "");
    } else {
        set_text(title, symbol_display(selected));
    }
    set_text(price, quote->available ? quote->price : "--");
    const char *period = chart_snapshot->displayed_period == CHART_DAILY ? "日 K 线" : "1 分钟 K 线";
    if (quote->pct[0]) {
        snprintf(line, sizeof(line), "%s%%%s%s · %s", quote->pct,
                 quote->change[0] ? "  " : "", quote->change, period);
    } else {
        snprintf(line, sizeof(line), "%s%s", period, global ? "" : " · 美元");
    }
    set_text(change, line);
    if (global) set_text(period_button, cn_period == CHART_MINUTE ? "日线" : "分钟");
    update_chart(true);
    if (!connected) strcpy(line, "Wi-Fi 未连接");
    else if (!clock_ready) strcpy(line, "正在对时");
    else if (quote_status == US_THROTTLED || chart_snapshot->status == US_THROTTLED) {
        strcpy(line, global ? "黄金外汇请求限流" : "美股请求限流");
    } else if (quote->available) {
        const char *t = quote->time;
        snprintf(line, sizeof(line), "%s%s %.2s-%.2s %.2s:%.2s:%.2s", global ? "源时间" : "腾讯 ET",
                 quote->stale ? " 缓存" : "", t + 4, t + 6, t + 8, t + 10, t + 12);
    } else if (quote_status == US_OK) strcpy(line, global ? "黄金外汇暂无报价" : "美股暂无成交数据");
    else if (quote_status == US_ERROR) strcpy(line, global ? "黄金外汇行情暂不可用" : "美股行情暂不可用");
    else strcpy(line, global ? "正在获取黄金外汇行情" : "正在获取美股行情");
    set_text(status, line);
}

static void update_quote(const Quote *quote, bool connected)
{
    char line[96];
    snprintf(line, sizeof(line), "%s%s%s", quote->name, quote->name[0] ? " · " : "", selected + 2);
    set_name_title(quote->name[0] ? quote->name : selected, selected + 2);
    set_text(price, quote->available ? quote->price : "--");
    bool daily = chart_snapshot->displayed_period == CHART_DAILY;
    bool fallback = daily && cn_period == CHART_MINUTE;
    const char *period = fallback ? "日线 · 暂无分钟线" : daily ? "日 K 线" : "1 分钟 K 线";
    const char *pct = quote->available && !fallback ? quote->pct : "";
    snprintf(line, sizeof(line), "%s%s%s", pct, pct[0] ? "%  ·  " : "", period);
    set_text(change, line);
    set_color(change, price_color(quote->pct));
    set_text(period_button, cn_period == CHART_MINUTE ? "日线" : "分钟");
    update_chart(false);
    bool cached = !connected || quote->stale || esp_timer_get_time() - quote->fetched_at > 45000000;
    if (quote->available) {
        const char *t = quote->time;
        snprintf(line, sizeof(line), "%s %.2s-%.2s %.2s:%.2s:%.2s", cached ? "已缓存" : "源时间",
                 t + 4, t + 6, t + 8, t + 10, t + 12);
        set_text(status, line);
        set_color(status, cached ? WARN : MUTED);
    } else {
        set_text(status, !connected ? "Wi-Fi 未连接" : !clock_ready ? "正在对时" :
                         quote->stale ? "暂无行情，请检查代码" : "正在获取行情");
    }
}

static void update_news(const Quote *quote, bool connected)
{
    char line[110];
    bool error = news_snapshot->state == NEWS_ERROR;
    bool cached = news_snapshot->count && (error || !connected);
    snprintf(line, sizeof(line), "%s · %s", quote->name[0] ? quote->name : symbol_display(selected),
             cached ? "缓存" : "新闻");
    set_text(title, line);
    for (size_t i = 0; i < NEWS_LIMIT; ++i) {
        bool show = i < news_snapshot->count;
        visible(news_box[i], show);
        if (!show) continue;
        const Article *article = &news_snapshot->items[i];
        set_text(news_title[i], article->title);
        snprintf(line, sizeof(line), "%.11s  %s", strlen(article->date) > 5 ? article->date + 5 : "", article->source);
        set_text(news_meta[i], line);
    }
    set_text(status, error ? (!connected ? "连上 Wi-Fi 后点重试" : "新闻获取失败，请重试") :
             news_snapshot->state == NEWS_READY ? "暂无相关报道" : "正在查询相关新闻");
    visible(status, news_snapshot->count == 0);
    visible(news_retry, error && !news_snapshot->count);
    if (news_offset && news_snapshot->count) {
        lv_obj_update_layout(news_list);
        lv_obj_scroll_to_y(news_list, news_offset, LV_ANIM_OFF);
        news_offset = 0;
    }
}

static void update_overview(const Quote quotes[OVERVIEW_COUNT], bool connected, UsStatus us_status)
{
    for (size_t i = 0; i < OVERVIEW_COUNT; ++i) {
        const Chart *chart = &overview_snapshot[i];
        const OverviewTile *tile = &overview_tiles[i];
        const Quote *quote = &quotes[i];
        bool occupied = chart->symbol[0] != '\0';
        bool us = is_us_symbol(chart->symbol) || is_global_symbol(chart->symbol);
        bool global = is_global_symbol(chart->symbol);
        const char *name = quote->name[0] ? quote->name : symbol_display(chart->symbol);
        set_text(tile->name, occupied ? name : "未选股票");
        bool cached_quote = quote->available &&
                            (!connected || quote->stale || esp_timer_get_time() - quote->fetched_at > 45000000);
        bool cached_chart = chart->count && (!connected || chart->status == US_ERROR);
        const char *period = chart->displayed_period == CHART_DAILY ? "日线" : "1m";
        set_text(tile->period, cached_quote || cached_chart ? "缓存" : occupied ? period : "");
        char amount[PRICE_SIZE + 1] = "";
        if (quote->available) snprintf(amount, sizeof(amount), "%s%s",
                                      is_us_symbol(chart->symbol) || !strcmp(chart->symbol, "fxXAUUSD") ? "$" : "", quote->price);
        else if (occupied) strcpy(amount, "--");
        const lv_font_t *font = &lv_font_montserrat_24;
        lv_point_t text_size;
        lv_txt_get_size(&text_size, amount, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        if (text_size.x > OVERVIEW_PRICE_WIDTH) {
            font = &lv_font_montserrat_20;
            lv_txt_get_size(&text_size, amount, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
            if (text_size.x > OVERVIEW_PRICE_WIDTH) font = &lv_font_montserrat_14;
        }
        if (lv_obj_get_style_text_font(tile->price, 0) != font) lv_obj_set_style_text_font(tile->price, font, 0);
        set_text(tile->price, amount);
        set_color(tile->price, quote->available && !cached_quote ? TEXT : MUTED);
        const char *message;
        if (!occupied) message = "添加自选后显示";
        else if (!connected) message = "Wi-Fi 未连接";
        else if (!clock_ready) message = "正在对时";
        else if (!global && us && (us_status == US_THROTTLED || chart->status == US_THROTTLED)) message = "美股请求限流";
        else if (chart->status == US_ERROR) message = "K 线获取失败";
        else if (chart->status == US_OK) message = "暂无 K 线";
        else message = "正在加载 K 线";
        set_text(tile->message, message);
        visible(tile->message, chart->count == 0);
        if (tile_dirty[i]) lv_obj_invalidate(tile->plot);
    }
}

static void update_screen(lv_timer_t *timer)
{
    // OTA rollback health checks must continue even when rendering is suspended.
    if (timer) update_heartbeat();
    if (!board_display_on()) return;
    if (notice_duration && lv_tick_elaps(notice_started) >= notice_duration) show_notice(NULL, 0);
    if (page == WIFI_LIST) {
        if (displayed_network == NET_SEARCH) show_wifi_rows();
        return;
    }
    if (page == WIFI_PROGRESS) {
        show_wifi_progress();
        return;
    }
    if (page == WIFI_PASSWORD) return;
    Quote quotes[ROWS_PER_PAGE] = {0};
    char symbols[ROWS_PER_PAGE][SYMBOL_SIZE];
    Quote selected_quote = {0};
    Quote overview_quotes[OVERVIEW_COUNT] = {0};
    char ip[16], ap_name[24];
    xSemaphoreTake(app_mutex, portMAX_DELAY);
    if (!clock_visible && page == WATCHLIST && app.settings.rotate_seconds && app.settings.count > rows &&
        lv_tick_elaps(last_turn) >= app.settings.rotate_seconds * 1000u) {
        watch_page = (watch_page + 1) % ((app.settings.count + rows - 1) / rows);
        last_turn = lv_tick_get();
        rendered_revision = UINT32_MAX;
    }
    if (app.pending_lookup[0]) {
        char symbol[SYMBOL_SIZE];
        strcpy(symbol, app.pending_lookup);
        app.pending_lookup[0] = '\0';
        xSemaphoreGive(app_mutex);
        lookup_return = WATCHLIST;
        input_market = 0;
        input_code[0] = 0;
        open_lookup(symbol);
        return;
    }
    uint32_t revision = app.revision;
    uint32_t settings_revision = app.settings_revision;
    bool synchronized = time(NULL) >= 1735689600;
    static uint32_t last_age_check;
    if (revision == rendered_revision && synchronized == clock_ready && lv_tick_elaps(last_age_check) < 5000) {
        xSemaphoreGive(app_mutex);
        return;
    }
    last_age_check = lv_tick_get();
    clock_ready = synchronized;
    size_t count = app.settings.count;
    bool settings_changed = settings_revision != rendered_settings;
    bool has_cached_quotes = false;
    if (page == WATCHLIST || page == OVERVIEW_PICKER) {
        unsigned *list_page = page == OVERVIEW_PICKER ? &picker_page : &watch_page;
        unsigned pages = (count + rows - 1) / rows;
        if (settings_changed) *list_page = 0;
        if (*list_page >= pages) *list_page = pages ? pages - 1 : 0;
        size_t first = *list_page * rows;
        size_t visible_count = count - first;
        if (visible_count > rows) visible_count = rows;
        memcpy(quotes, app.quotes + first, visible_count * sizeof(*quotes));
        memcpy(symbols, app.settings.symbols + first, visible_count * sizeof(*symbols));
        for (size_t i = 0; i < count; ++i) {
            if (app.quotes[i].available && app.quotes[i].stale) {
                has_cached_quotes = true;
                break;
            }
        }
    }
    strcpy(ip, app.ip);
    strcpy(ap_name, app.ap_name);
    bool ap_active = app.ap_active;
    if (!ap_active) offered_setup = false;
    if (ap_active && !ip[0] && !offered_setup && (page == WATCHLIST || page == QUOTE || page == OVERVIEW)) {
        offered_setup = true;
        xSemaphoreGive(app_mutex);
        wifi_return = WATCHLIST;
        start_search(NULL);
        return;
    }
    if (ip[0] && (page == JOIN_WIFI || page == JOIN_WEB)) {
        xSemaphoreGive(app_mutex);
        render(WATCHLIST);
        return;
    }
    UsStatus us_status = app.us_status;
    UsStatus global_status = app.global_status;
    VoiceState voice_state = app.voice_state;
    uint32_t voice_revision = app.voice_revision;
    int index = -1;
    for (size_t i = 0; i < count; ++i) {
        if (!strcmp(selected, app.settings.symbols[i])) index = i;
    }
    if (index < 0 && temporary_selection && strcmp(selected, app.lookup_symbol) == 0) index = LOOKUP_SLOT;
    bool quote_open = page == QUOTE;
    if (index >= 0 && (quote_open || page == NEWS_PAGE)) selected_quote = app.quotes[index];
    int battery = app.battery_percent;
    bool charging = app.charging;
    if (page == NEWS_PAGE && index >= 0 && (rendered_revision == UINT32_MAX ||
        news_snapshot->fetched_at != app.news[index].fetched_at || news_snapshot->state != app.news[index].state)) {
        *news_snapshot = app.news[index];
    }
    if (quote_open) {
        chart_dirty = rendered_revision == UINT32_MAX || memcmp(chart_snapshot, app.chart, sizeof(Chart));
        if (chart_dirty) *chart_snapshot = *app.chart;
        if (strcmp(chart_snapshot->symbol, selected) != 0) {
            chart_snapshot->count = 0;
            chart_snapshot->displayed_period = is_us_symbol(selected) && !is_global_symbol(selected) ? CHART_MINUTE : cn_period;
        }
    }
    if (page == OVERVIEW) {
        for (size_t i = 0; i < OVERVIEW_COUNT; ++i) {
            int overview_index = overview_watch_index(i);
            const char *symbol = overview_index >= 0 ? app.settings.symbols[overview_index] : "";
            tile_dirty[i] = rendered_revision == UINT32_MAX || memcmp(&overview_snapshot[i], &app.overview[i], sizeof(Chart));
            if (!strcmp(app.overview[i].symbol, symbol)) {
                if (tile_dirty[i]) overview_snapshot[i] = app.overview[i];
            }
            else {
                memset(&overview_snapshot[i], 0, sizeof(Chart));
                strcpy(overview_snapshot[i].symbol, symbol);
            }
            if (overview_index >= 0) overview_quotes[i] = app.quotes[overview_index];
        }
    }
    int64_t now = esp_timer_get_time();
    for (unsigned i = 0; i < rows; ++i) {
        if (quotes[i].available && now - quotes[i].fetched_at > 45000000) {
            quotes[i].stale = true;
            has_cached_quotes = true;
        }
    }
    if (selected_quote.available && now - selected_quote.fetched_at > 45000000) selected_quote.stale = true;
    xSemaphoreGive(app_mutex);
    rendered_revision = revision;
    if (page == WATCHLIST || page == UPDATE_PAGE) {
        char level[16] = "";
        if (battery >= 0) snprintf(level, sizeof(level), "%s%d%%", charging ? "+" : "", battery);
        set_text(battery_label, level);
        set_color(battery_label, charging ? MINT : battery <= 20 ? WARN : MUTED);
    }
    bool selection_removed = index < 0 && (quote_open || page == NEWS_PAGE || page == ARTICLE_PAGE);
    if (settings_changed) {
        rendered_settings = settings_revision;
        watch_page = 0;
        if (page == MANAGE_PAGE || page == EDIT_PAGE || page == REMOVE_PAGE) {
            render(page);
            return;
        }
        if (page == NEWS_PAGE && !selection_removed) market_request_news(selected);
        if (quote_open && !selection_removed) market_chart_select(selected,
            is_us_symbol(selected) && !is_global_symbol(selected) ? CHART_MINUTE : cn_period);
        if (page == OVERVIEW) market_overview_select(true);
    }
    if (selection_removed) {
        render(WATCHLIST);
        return;
    }
    if (page == WATCHLIST || page == OVERVIEW_PICKER) {
        update_watchlist(ip, ap_active, count, has_cached_quotes, quotes, symbols);
    }
    if (page == OVERVIEW) update_overview(overview_quotes, ip[0] != '\0', us_status);
    update_voice_notice(voice_revision, voice_state, ip[0] != '\0');
    if (quote_open) {
        can_add = index == LOOKUP_SLOT;
        set_text(pin_button, can_add ? (is_us_symbol(selected) ? "加入自选" : "加自选") : index == 0 ? "已置顶" : "置顶");
        if (is_us_symbol(selected) || is_global_symbol(selected)) {
            update_us_quote(&selected_quote, ip[0], us_status, global_status);
        } else update_quote(&selected_quote, ip[0]);
    }
    if (page == NEWS_PAGE) update_news(&selected_quote, ip[0]);
    if (page == UPDATE_PAGE) show_update();
    if (page == ABOUT_PAGE) {
        char ssid[33];
        xSemaphoreTake(app_mutex, portMAX_DELAY);
        strcpy(ssid, app.ip[0] ? app.settings.ssid : "未连接");
        xSemaphoreGive(app_mutex);
        set_text(status, ssid);
    }
    if (page == ADMIN_PAGE) {
        char address[40] = "正在连接 Wi-Fi";
        if (ip[0] || ap_active) snprintf(address, sizeof(address), "http://%s", ip[0] ? ip : "192.168.4.1");
        set_text(status, ip[0] ? "手机与设备连接同一 Wi-Fi" : ap_active ? "手机先连接设备热点" : "正在连接 Wi-Fi");
        set_text(setup_address, ip[0] || ap_active ? address : "");
        set_text(setup_note, !ip[0] && ap_active ? ap_name : "");
        set_text(setup_key, app.setup_key);
    }
}

void screen_reload_fonts(void)
{
    if (root) render(page);
}

bool screen_power_back(void)
{
    if (page != WATCHLIST) {
        render(WATCHLIST);
        return true;
    }
    return false;
}

void screen_start(void)
{
    chart_snapshot = heap_caps_calloc(1 + OVERVIEW_COUNT, sizeof(*chart_snapshot), MALLOC_CAP_SPIRAM);
    news_snapshot = heap_caps_calloc(1, sizeof(*news_snapshot), MALLOC_CAP_SPIRAM);
    assert(chart_snapshot && news_snapshot);
    overview_snapshot = chart_snapshot + 1;
    lv_obj_t *screen = lv_scr_act();
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(screen, swipe_screen, LV_EVENT_GESTURE, NULL);
    lv_obj_t *content = box(screen, 0, 0, DISPLAY_DIAMETER, DISPLAY_DIAMETER, BG, 0);
    root = content;
    settings_pull = box(lv_layer_top(), 132, 0, 202, 30, BG, 0);
    lv_obj_set_style_bg_opa(settings_pull, LV_OPA_TRANSP, 0);
    lv_obj_clear_flag(settings_pull, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_add_event_cb(settings_pull, pull_settings, LV_EVENT_GESTURE, NULL);
    lv_obj_t *grip = box(settings_pull, 79, 15, 44, 4, 0x4a626c, 2);
    lv_obj_clear_flag(grip, LV_OBJ_FLAG_CLICKABLE);
    clock_panel = box(lv_layer_top(), 0, 0, 466, 466, BG, 0);
    clock_time = centered_label(clock_panel, 151, 424, &clock_font, TEXT, "--:--");
    clock_date = centered_label(clock_panel, 306, 240, &stock_font, MINT, "");
    visible(clock_panel, false);
    lv_timer_create(update_clock, 1000, NULL);
    notice_box = box(lv_layer_top(), 83, 101, 300, 44, 0x1b3c38, 15);
    lv_obj_clear_flag(notice_box, LV_OBJ_FLAG_CLICKABLE);
    notice_label = centered_label(notice_box, 10, 280, &stock_font, TEXT, "");
    visible(notice_box, false);
    rows = app.settings.compact ? 4 : 3;
    if (!app.settings.ssid[0]) {
        offered_setup = true;
        if (network_search()) render(WIFI_LIST);
        else render(JOIN_WIFI);
    }
    else if (app.settings.start_page == 2 && app.settings.count) {
        strcpy(selected, app.settings.symbols[0]);
        render(QUOTE);
    } else render(app.settings.start_page == 1 ? OVERVIEW : WATCHLIST);
    lv_timer_create(update_screen, 100, NULL);
    if (!stock_font_loaded()) show_notice("外置中文字库未装，可在配网页上传", 8000);
}

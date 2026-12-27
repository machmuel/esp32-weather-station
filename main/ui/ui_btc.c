#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

#include "bsp/board.h"
#include "esp_log.h"
#include "net/bitcoin.h"
#include "net/wifi_manager.h"
#include "ui/fonts/ui_fonts.h"
#include "ui/ui.h"
#include "ui/ui_priv.h"

#define SX(v) ((int)((v) * BSP_LCD_H_RES / 480))
#define SY(v) ((int)((v) * BSP_LCD_V_RES / 270))

static lv_obj_t *s_scr;
static lv_obj_t *s_clock;
static lv_obj_t *s_price;
static lv_obj_t *s_low;
static lv_obj_t *s_change;
static lv_obj_t *s_high;
static lv_obj_t *s_sats;
static lv_obj_t *s_chart;
static lv_obj_t *s_chart_glow;
static lv_obj_t *s_range[6];
static lv_obj_t *s_range_label[6];
static bitcoin_data_t s_data;
static bool s_has_data;
static lv_timer_t *s_timer;

static const char *RANGES[] = {"1H", "24H", "1W", "1M", "1J", "MAX"};
static lv_color_t btc_color(void)
{
    return lv_color_hex(0xFF6725);
}

static lv_color_t green_color(void)
{
    return lv_color_hex(0x32C968);
}

static lv_color_t muted_color(void)
{
    return lv_color_hex(0x6F7A91);
}

static void format_usd(long long value, char *buf, size_t size)
{
    char raw[32];
    snprintf(raw, sizeof(raw), "%lld", value);
    size_t in_len = strlen(raw);
    size_t commas = in_len > 3 ? (in_len - 1) / 3 : 0;
    if (size < in_len + commas + 2) {
        if (size > 0) {
            buf[0] = '\0';
        }
        return;
    }
    size_t out_len = 1;
    buf[0] = '$';
    for (size_t i = 0; i < in_len; i++) {
        if (i > 0 && (in_len - i) % 3 == 0) {
            buf[out_len++] = ',';
        }
        buf[out_len++] = raw[i];
    }
    buf[out_len] = '\0';
}

static void format_usd_simple(double value, char *buf, size_t size)
{
    format_usd((long long)value, buf, size);
}

static void format_change(double value, char *buf, size_t size)
{
    char sign = value >= 0 ? '+' : '-';
    double abs_value = value < 0 ? -value : value;
    snprintf(buf, size, "%c %.2f %%", sign, abs_value);
}

static void clock_update(lv_timer_t *timer)
{
    (void)timer;
    time_t now = time(NULL);
    struct tm tm;
    char buf[6];
    if (now > 1577836800 && localtime_r(&now, &tm)) {
        strftime(buf, sizeof(buf), "%H:%M", &tm);
    } else {
        strcpy(buf, "19:28");
    }
    lv_label_set_text(s_clock, buf);
}

static void paint_range(bitcoin_range_t range)
{
    for (size_t i = 0; i < 6; i++) {
        bool active = i == (size_t)range;
        lv_obj_set_style_bg_opa(s_range[i], active ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        lv_obj_set_style_bg_color(s_range[i], btc_color(), 0);
        lv_obj_set_style_border_width(s_range[i], active ? SX(1) : 0, 0);
        lv_obj_set_style_border_color(s_range[i], btc_color(), 0);
        lv_obj_set_style_text_color(s_range_label[i], active ? lv_color_hex(0xFFFFFF) : muted_color(), 0);
    }
}

static void range_clicked(lv_event_t *e)
{
    lv_obj_t *selected = lv_event_get_target(e);
    bitcoin_range_t range = (bitcoin_range_t)(uintptr_t)lv_obj_get_user_data(selected);
    paint_range(range);
    const ui_cmd_t cmd = {
        .type = UI_CMD_BTC_RANGE,
        .btc_range = range,
    };
    ui_post_cmd(&cmd);
}

static void settings_clicked(lv_event_t *e)
{
    (void)e;
    ui_show_settings();
}

static void add_range_button(lv_obj_t *parent, int i)
{
    int start_x = SX(173);
    int spacing = SX(44);
    s_range[i] = lv_button_create(parent);
    lv_obj_remove_style(s_range[i], NULL, LV_PART_MAIN);
    lv_obj_set_size(s_range[i], SX(i == 5 ? 40 : 38), SY(20));
    lv_obj_set_pos(s_range[i], start_x + i * spacing, SY(248));
    lv_obj_set_style_radius(s_range[i], SY(10), 0);
    lv_obj_set_style_bg_opa(s_range[i], LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_range[i], 0, 0);
    lv_obj_clear_flag(s_range[i], LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(s_range[i], range_clicked, LV_EVENT_CLICKED, NULL);
    lv_obj_set_user_data(s_range[i], (void *)(uintptr_t)i);

    s_range_label[i] = lv_label_create(s_range[i]);
    lv_obj_center(s_range_label[i]);
    lv_obj_set_style_text_font(s_range_label[i], &lv_font_ui_12, 0);
    lv_obj_set_style_text_color(s_range_label[i], i == 5 ? lv_color_hex(0xFFFFFF) : muted_color(), 0);
    lv_label_set_text(s_range_label[i], RANGES[i]);
}

static void make_chart(void)
{
    s_chart_glow = lv_line_create(s_scr);
    s_chart = lv_line_create(s_scr);

    lv_obj_set_pos(s_chart_glow, 0, 0);
    lv_obj_set_size(s_chart_glow, LV_PCT(100), LV_PCT(100));
    lv_obj_set_pos(s_chart, 0, 0);
    lv_obj_set_size(s_chart, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_line_width(s_chart_glow, SY(5), 0);
    lv_obj_set_style_line_opa(s_chart_glow, LV_OPA_30, 0);
    lv_obj_set_style_line_color(s_chart_glow, green_color(), 0);
    lv_obj_set_style_line_width(s_chart, SX(2), 0);
    lv_obj_set_style_line_color(s_chart, green_color(), 0);
    lv_obj_clear_flag(s_chart_glow, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(s_chart, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
}

static lv_point_precise_t s_points[BITCOIN_HISTORY_MAX];

static void redraw_chart(void)
{
    static const double fallback[] = {
        67300, 66900, 68100, 68500, 67200, 64800, 65500, 64400,
        61000, 63200, 62000, 63200, 65200, 64500, 68100, 67400,
        66300, 67000, 68300, 70200, 73600, 71800, 71100, 72400,
        71800, 70900, 69300, 70100, 70600, 70200, 69900, 71300
    };

    const double *values = s_data.history_count ? s_data.history : fallback;
    size_t count = s_data.history_count ? s_data.history_count : sizeof(fallback) / sizeof(fallback[0]);
    if (count > BITCOIN_HISTORY_MAX) {
        count = BITCOIN_HISTORY_MAX;
    }
    if (count == 1) {
        s_points[0].x = SX(0);
        s_points[0].y = SY(150);
        s_points[1].x = SX(479);
        s_points[1].y = SY(150);
        lv_line_set_points(s_chart, s_points, 2);
        lv_line_set_points(s_chart_glow, s_points, 2);
        return;
    }

    double min = values[0];
    double max = values[0];
    for (size_t i = 1; i < count; i++) {
        if (values[i] < min) min = values[i];
        if (values[i] > max) max = values[i];
    }
    if (max - min < 1.0) max = min + 1.0;

    int chart_left = SX(0);
    int chart_right = SX(479);
    int chart_top = SY(85);
    int chart_bottom = SY(229);
    for (size_t i = 0; i < count; i++) {
        int x = chart_left + (int)(i * (chart_right - chart_left) / (count - 1));
        int y = chart_bottom - (int)((values[i] - min) * (chart_bottom - chart_top) / (max - min));
        s_points[i].x = x;
        s_points[i].y = y;
    }
    lv_line_set_points(s_chart, s_points, count);
    lv_line_set_points(s_chart_glow, s_points, count);
}

lv_obj_t *ui_btc_create(void)
{
    s_scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(s_scr, lv_color_hex(0x0A0B0F), 0);
    lv_obj_clear_flag(s_scr, LV_OBJ_FLAG_SCROLLABLE);

    s_clock = lv_label_create(s_scr);
    lv_obj_set_pos(s_clock, SX(381), SY(12));
    lv_obj_set_style_text_font(s_clock, &lv_font_ui_16, 0);
    lv_obj_set_style_text_color(s_clock, muted_color(), 0);
    lv_label_set_text(s_clock, "19:28");

    lv_obj_t *gear = lv_obj_create(s_scr);
    lv_obj_remove_style_all(gear);
    lv_obj_set_pos(gear, SX(438), SY(9));
    lv_obj_set_size(gear, SX(28), SY(28));
    lv_obj_set_style_radius(gear, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(gear, lv_color_hex(0xE9EDF4), 0);
    lv_obj_set_style_bg_opa(gear, LV_OPA_COVER, 0);
    lv_obj_add_flag(gear, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(gear, settings_clicked, LV_EVENT_CLICKED, NULL);

    lv_obj_t *gear_dot = lv_obj_create(gear);
    lv_obj_remove_style_all(gear_dot);
    lv_obj_set_size(gear_dot, SX(10), SY(10));
    lv_obj_center(gear_dot);
    lv_obj_set_style_radius(gear_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(gear_dot, lv_color_hex(0x2A3040), 0);
    lv_obj_set_style_bg_opa(gear_dot, LV_OPA_COVER, 0);

    s_price = lv_label_create(s_scr);
    lv_obj_set_pos(s_price, SX(55), SY(50));
    lv_obj_set_style_text_font(s_price, &lv_font_ui_48, 0);
    lv_obj_set_style_text_color(s_price, lv_color_hex(0xF2F3F6), 0);
    lv_obj_set_style_text_letter_space(s_price, SY(-2), 0);

    s_low = lv_label_create(s_scr);
    lv_obj_set_pos(s_low, SX(31), SY(121));
    lv_obj_set_style_text_font(s_low, &lv_font_ui_12, 0);
    lv_obj_set_style_text_color(s_low, muted_color(), 0);

    s_change = lv_label_create(s_scr);
    lv_obj_set_pos(s_change, SX(188), SY(121));
    lv_obj_set_style_text_font(s_change, &lv_font_ui_14, 0);
    lv_obj_set_style_text_color(s_change, lv_color_hex(0x21C56B), 0);

    s_high = lv_label_create(s_scr);
    lv_obj_set_pos(s_high, SX(309), SY(121));
    lv_obj_set_style_text_font(s_high, &lv_font_ui_12, 0);
    lv_obj_set_style_text_color(s_high, muted_color(), 0);

    s_sats = lv_label_create(s_scr);
    lv_obj_set_pos(s_sats, SX(172), SY(147));
    lv_obj_set_style_text_font(s_sats, &lv_font_ui_12, 0);
    lv_obj_set_style_text_color(s_sats, muted_color(), 0);

    lv_obj_t *baseline = lv_obj_create(s_scr);
    lv_obj_remove_style_all(baseline);
    lv_obj_set_pos(baseline, 0, SY(229));
    lv_obj_set_size(baseline, SX(480), SY(1));
    lv_obj_set_style_bg_color(baseline, lv_color_hex(0x1D5F3A), 0);
    lv_obj_set_style_bg_opa(baseline, LV_OPA_COVER, 0);

    make_chart();

    for (int i = 0; i < 6; i++) {
        add_range_button(s_scr, i);
    }
    lv_obj_set_style_bg_opa(s_range[5], LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_range[5], SX(1), 0);
    lv_obj_set_style_border_color(s_range[5], btc_color(), 0);
    lv_obj_set_style_text_color(s_range_label[5], lv_color_hex(0xFFFFFF), 0);

    memset(&s_data, 0, sizeof(s_data));
    s_data.price_usd = 69313;
    s_data.change_24h = 2.49;
    s_data.low_24h = 69000;
    s_data.high_24h = 107425;
    s_data.range = BITCOIN_RANGE_MAX;
    paint_range(s_data.range);
    s_has_data = true;
    ui_btc_update(&s_data);

    s_timer = lv_timer_create(clock_update, 1000, NULL);
    clock_update(NULL);
    return s_scr;
}

void ui_btc_retranslate(void)
{
    /* The Bitcoin view is intentionally language-neutral. */
}

void ui_btc_update(const bitcoin_data_t *data)
{
    if (!data) return;
    s_data = *data;
    s_has_data = true;
    paint_range(data->range);

    char price[32];
    format_usd_simple(data->price_usd, price, sizeof(price));
    lv_label_set_text(s_price, price);

    char low[64];
    char low_value[32];
    format_usd_simple(data->low_24h, low_value, sizeof(low_value));
    snprintf(low, sizeof(low), "Tief %s", low_value);
    lv_label_set_text(s_low, low);

    char change[32];
    format_change(data->change_24h, change, sizeof(change));
    lv_label_set_text(s_change, change);

    char high[64];
    char high_value[32];
    format_usd_simple(data->high_24h, high_value, sizeof(high_value));
    snprintf(high, sizeof(high), "Hoch %s", high_value);
    lv_label_set_text(s_high, high);

    if (data->price_usd > 0) {
        char sats[32];
        snprintf(sats, sizeof(sats), "%.0f sats/$", 100000000.0 / data->price_usd);
        lv_label_set_text(s_sats, sats);
    }
    redraw_chart();
}

void ui_btc_restore_range(void)
{
    paint_range(s_data.range);
}

bool ui_btc_has_data(void)
{
    return s_has_data;
}

void ui_btc_set_busy(bool busy)
{
    (void)busy;
}

void ui_btc_set_link(wifi_mgr_state_t state, int8_t rssi)
{
    (void)state;
    (void)rssi;
}

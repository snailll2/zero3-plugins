/* saver-clock：saver-factory 示例 —— 屏保期全屏画布（数字时钟 + 日期 + 天气）。
 * 契约见 sdk/include/z3/saver_plugin.h 与 sdk/docs/ui-saver-plugin.md：
 *  - create 里只创建 parent 之下的对象；不得创建可点击对象（点击归屏保唤醒）；
 *  - LVGL timer 允许但必须低频；suspend 之后不得再安排任何重绘工作；
 *  - destroy 释放全部资源；宿主在 destroy 之后才删除 parent。
 * 天气：host->find("weather") 解析宿主提供的气温数据源（天气插件 weather.city.*
 * 或 HA 温度传感器），host->find("weather_humidity") 解析湿度数据源；两者都可能
 * 不存在/暂无数据，显示 "--" 即可。 */
#include "z3/saver_plugin.h"
#include "lvgl.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#ifndef Z3_SAVER_HOST_ABI
#error Set the exact target host ABI (zero3-saver-host-v2)
#endif

typedef struct {
    const z3_saver_host *host;
    lv_obj_t *clock, *date, *weather;
    lv_timer_t *timer;
    uint32_t ink, muted, accent;
    char temp_id[Z3_RESOURCE_ID_CAP];
    char hum_id[Z3_RESOURCE_ID_CAP];
    unsigned retry;
} saver_view;

static uint32_t rgb565(uint16_t c) {
    return (((uint32_t)((c >> 11) & 31) * 255 / 31) << 16) |
           (((uint32_t)((c >> 5) & 63) * 255 / 63) << 8) |
           ((uint32_t)(c & 31) * 255 / 31);
}

static void render_clock(saver_view *v) {
    time_t now = time(NULL);
    struct tm local;
    char hhmm[32] = "--:--", date[40] = "";
    if (now != (time_t)-1 && localtime_r(&now, &local)) {
        if (!strftime(hhmm, sizeof hhmm, "%H:%M", &local)) strcpy(hhmm, "--:--");
        if (!strftime(date, sizeof date, "%Y-%m-%d %a", &local)) date[0] = 0;
    }
    lv_label_set_text(v->clock, hhmm);
    lv_label_set_text(v->date, date);
}

static const z3_value *res_field(const z3_resource *r, const char *key) {
    if (!r || !key) return NULL;
    for (size_t i = 0; i < r->field_count && i < Z3_FIELD_MAX; i++)
        if (!strcmp(r->fields[i].key, key)) return &r->fields[i].value;
    return NULL;
}

static bool val_number(const z3_value *val, double *out) {
    if (!val || !out) return false;
    if (val->kind == Z3_V_REAL) { *out = val->as.real; return true; }
    if (val->kind == Z3_V_INT) { *out = (double)val->as.i; return true; }
    return false;
}

/* Resolve weather sources once available; retries lazily from the tick
 * because the runtime catalog may still be warming up at mount time. */
static void resolve_weather(saver_view *v) {
    if (!v->host || !v->host->find) return;
    if (!v->temp_id[0]) {
        char id[Z3_RESOURCE_ID_CAP] = "";
        if (!v->host->find(v->host->context, "weather", id, sizeof id) && id[0]) {
            if (!v->host->watch(v->host->context, id)) strcpy(v->temp_id, id);
        }
    }
    if (!v->hum_id[0]) {
        char id[Z3_RESOURCE_ID_CAP] = "";
        if (!v->host->find(v->host->context, "weather_humidity", id, sizeof id) &&
            id[0] && strcmp(id, v->temp_id)) {
            if (!v->host->watch(v->host->context, id)) strcpy(v->hum_id, id);
        }
    }
}

static void render_weather(saver_view *v) {
    char text[96] = "--";
    if (v->host && v->host->snapshot) {
        z3_resource r;
        double temp = 0, hum = 0;
        bool has_temp = false, has_hum = false;
        if (v->temp_id[0] && !v->host->snapshot(v->host->context, v->temp_id, &r) &&
            (r.quality == Z3_VALID || r.quality == Z3_STALE)) {
            const z3_value *val = res_field(&r, "value"), *state = res_field(&r, "state_text");
            const z3_value *unit = res_field(&r, "unit"), *h = res_field(&r, "humidity");
            if (val_number(val, &temp)) has_temp = true;
            else if (state && state->kind == Z3_V_STRING && state->as.text[0]) {
                /* 传感器资源把数值放在 state_text；天气资源那里是文字条件。 */
                char *end = NULL;
                double parsed = strtod(state->as.text, &end);
                if (end && end != state->as.text) { temp = parsed; has_temp = true; }
            }
            if (val_number(h, &hum)) has_hum = true;
            const char *unit_text = unit && unit->kind == Z3_V_STRING ? unit->as.text : "";
            if (has_temp) {
                snprintf(text, sizeof text, "%.1f%s", temp, unit_text[0] ? unit_text : "°C");
            }
        }
        if (!has_hum && v->hum_id[0] &&
            !v->host->snapshot(v->host->context, v->hum_id, &r) &&
            (r.quality == Z3_VALID || r.quality == Z3_STALE)) {
            const z3_value *val = res_field(&r, "value"), *unit = res_field(&r, "unit");
            if (val_number(val, &hum)) has_hum = true;
            if (has_hum) {
                const char *unit_text = unit && unit->kind == Z3_V_STRING ? unit->as.text : "%";
                char hum_text[32];
                snprintf(hum_text, sizeof hum_text, "%.0f%s", hum, unit_text[0] ? unit_text : "%");
                if (has_temp) snprintf(text + strlen(text), sizeof text - strlen(text), "  %s", hum_text);
                else snprintf(text, sizeof text, "%s", hum_text);
            }
        }
    }
    lv_label_set_text(v->weather, text);
}

static void tick(lv_timer_t *t) {
    saver_view *v = lv_timer_get_user_data(t);
    render_clock(v);
    if (!v->temp_id[0] && (++v->retry % 15u) == 0u) resolve_weather(v);
    render_weather(v);
}

static int create(void *ctx, const z3_saver_host *host, void *parent,
                  int width, int height, void **out) {
    (void)ctx; (void)width; (void)height;
    saver_view *v = calloc(1, sizeof *v);
    if (!v) return Z3_FAILED;
    v->host = host;
    lv_obj_t *root = lv_obj_create((lv_obj_t *)parent);
    if (!root) { free(v); return Z3_FAILED; }
    lv_obj_remove_style_all(root);
    lv_obj_set_size(root, LV_PCT(100), LV_PCT(100));
    lv_obj_set_pos(root, 0, 0);
    lv_obj_set_scrollable(root, false);
    lv_obj_set_clickable(root, false); /* 点击穿透给屏保唤醒 */

    z3_theme theme;
    if (!host->theme(host->context, &theme)) {
        lv_obj_set_style_bg_color(root, lv_color_hex(rgb565(theme.background)), 0);
        v->ink = rgb565(theme.text);
        v->muted = rgb565(theme.disabled);
        v->accent = rgb565(theme.accent);
    } else {
        v->ink = 0xffffff;
        v->muted = 0x9aaec1;
        v->accent = 0x66d3ff;
    }
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);

    v->clock = lv_label_create(root);
    v->date = lv_label_create(root);
    v->weather = lv_label_create(root);
    if (!v->clock || !v->date || !v->weather) { free(v); return Z3_FAILED; }
    lv_obj_set_clickable(v->clock, false);
    lv_obj_set_clickable(v->date, false);
    lv_obj_set_clickable(v->weather, false);
    lv_obj_set_style_text_color(v->clock, lv_color_hex(v->ink), 0);
    lv_obj_set_style_text_color(v->date, lv_color_hex(v->muted), 0);
    lv_obj_set_style_text_color(v->weather, lv_color_hex(v->accent), 0);
    lv_obj_set_style_text_font(v->clock, &lv_font_montserrat_40, 0);
    lv_obj_set_style_text_font(v->weather, &lv_font_montserrat_20, 0);
    lv_obj_align(v->clock, LV_ALIGN_CENTER, 0, -36);
    lv_obj_align(v->date, LV_ALIGN_CENTER, 0, 30);
    lv_obj_align(v->weather, LV_ALIGN_CENTER, 0, 72);
    render_clock(v);
    resolve_weather(v);
    render_weather(v);

    v->timer = lv_timer_create(tick, 1000, v); /* 每秒一次；suspend 后暂停 */
    if (!v->timer) { free(v); return Z3_FAILED; }
    *out = v;
    return Z3_OK;
}

static void suspend(void *ctx, void *inst) {
    (void)ctx;
    saver_view *v = inst;
    if (v && v->timer) lv_timer_pause(v->timer);
}

static void resume(void *ctx, void *inst) {
    (void)ctx;
    saver_view *v = inst;
    if (v && v->timer) {
        render_clock(v);
        render_weather(v);
        lv_timer_resume(v->timer);
    }
}

static void destroy(void *ctx, void *inst) {
    (void)ctx;
    saver_view *v = inst;
    if (!v) return;
    if (v->host) {
        if (v->temp_id[0]) (void)v->host->unwatch(v->host->context, v->temp_id);
        if (v->hum_id[0]) (void)v->host->unwatch(v->host->context, v->hum_id);
    }
    if (v->timer) lv_timer_delete(v->timer);
    free(v);
}

static const z3_saver_plugin_factory factories[] = {{
    .component = "clock",
    .create = create,
    .suspend = suspend,
    .resume = resume,
    .destroy = destroy,
}};

static const z3_saver_plugin_factory *factories_at(uint32_t i) {
    return i < sizeof factories / sizeof factories[0] ? &factories[i] : NULL;
}

static const z3_ui_saver_plugin plugin = {
    Z3_UI_SAVER_PLUGIN_ABI, sizeof(z3_ui_saver_plugin),
    "saver-clock", Z3_SAVER_HOST_ABI,
    1, factories_at
};

Z3_UI_SAVER_EXPORT const z3_ui_saver_plugin *z3_ui_saver_entry(void) {
    return &plugin;
}

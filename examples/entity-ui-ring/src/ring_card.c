#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "ring_card.h"
#include "z3/resource.h"
#include "z3/i18n.h"
#include <lvgl.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Descriptor table: mirrors ring-factories.json. The signed catalog owns the
 * designer-facing copy; this table drives runtime registration, editor
 * metadata and the domain-specific rendering branches. */
static const ring_factory_decl ring_decls[] = {
    {"switch", "开关", "toggle-right", "设备控制"},
    {"input_boolean", "虚拟开关", "toggle-right", "设备控制"},
    {"light", "灯光", "lightbulb", "设备控制"},
    {"sensor", "传感器", "gauge", "状态监测"},
    {"binary_sensor", "二态传感器", "gauge", "状态监测"},
    {"climate", "空调", "thermometer", "设备控制"},
    {"cover", "窗帘", "blinds", "设备控制"},
    {"fan", "风扇", "fan", "设备控制"},
};
#define RING_FACTORY_COUNT (sizeof ring_decls / sizeof ring_decls[0])

size_t z3_ring_factory_count(void) { return RING_FACTORY_COUNT; }

enum { TH_BACKGROUND = 0, TH_CARD = 1, TH_TEXT = 2, TH_ACCENT = 3, TH_MUTED = 4 };
enum {
    CTRL_NONE = 0,
    CTRL_SLIDER = 1u << 0,
    CTRL_STEPS = 1u << 1,
    CTRL_COVER = 1u << 2,
};

/* Ring card state. All strings are owned; all LVGL objects live under root
 * and die with it. calloc means zero is "unknown" everywhere. Tap handlers
 * never see the z3_resource (the factory contract passes it only to update),
 * so the parsed capability bits below are what they act on. */
typedef struct ring {
    z3_widget *host;
    char domain[24];
    bool visible, online, stale;
    /* Layout */
    lv_obj_t *root, *card_face, *arc, *center, *icon, *value_label, *unit_label;
    lv_obj_t *status_label;    /* compact: inside the ring */
    lv_obj_t *panel;           /* rich: right column */
    lv_obj_t *name_label, *panel_status, *controls;
    lv_obj_t *slider, *minus, *plus;
    bool rich;
    unsigned controls_mask;
    int w, h;
    /* Theme (z3_theme RGB565 order). */
    uint16_t theme[5];
    /* Last image source applied to the icon; lv_image_set_src has no
     * same-value short path (it decodes the header and invalidates). */
    const void *icon_src;
    /* Parsed snapshot */
    char name[96];
    bool power, power_known;
    double pct;
    bool pct_known;
    bool on_like;
    char value_text[96];
    char unit_text[16];
    char status_text[96];
    /* Cached action capabilities + control ranges (from the action specs). */
    bool can_power, can_brightness, can_target, can_fan, can_cover;
    double bright_lo, bright_hi;
    double target_lo, target_hi, target_value, target_step;
    double fan_lo, fan_hi;
    /* Tap-reject hint. */
    lv_obj_t *hint;
    lv_timer_t *hint_timer;
    uint32_t hint_at;
    z3_i18n *i18n;
} ring;

/* Host-supplied fonts first (CJK-capable on the panel), generated Editor
 * slots second, Montserrat last — the same ladder entity-ui uses. */
extern lv_font_t *z3_px11 __attribute__((weak));
extern lv_font_t *z3_px12 __attribute__((weak));
extern lv_font_t *z3_px13 __attribute__((weak));
extern lv_font_t *z3_px14 __attribute__((weak));
extern lv_font_t *z3_px18 __attribute__((weak));
extern lv_font_t *z3_px20 __attribute__((weak));
extern lv_font_t *z3_px24 __attribute__((weak));
extern lv_font_t *z3_px34 __attribute__((weak));
extern lv_font_t *z3_bold24 __attribute__((weak));
extern lv_font_t *z3_bold26 __attribute__((weak));
extern lv_font_t *z3_bold62 __attribute__((weak));

static const lv_font_t *ring_font(const ring *c, unsigned px, int emphasis)
{
    const lv_font_t *f = (c && c->host)
        ? (const lv_font_t *)z3_widget_font(c->host,
              emphasis ? Z3_WIDGET_FONT_EMPHASIS : Z3_WIDGET_FONT_REGULAR, px)
        : NULL;
    if (f) return f;
#define SLOT(name) ((name) ? (const lv_font_t *)(*(name)) : NULL)
    if (emphasis) {
        if (px >= 62) { const lv_font_t *x = SLOT(&z3_bold62); if (x) return x; }
        if (px >= 26) { const lv_font_t *x = SLOT(&z3_bold26); if (x) return x;
                        x = SLOT(&z3_px24); if (x) return x; }
        { const lv_font_t *x = SLOT(&z3_bold24); if (x) return x; }
        return &lv_font_montserrat_14;
    }
    switch (px) {
    case 11: { const lv_font_t *x = SLOT(&z3_px11); if (x) return x; break; }
    case 12: { const lv_font_t *x = SLOT(&z3_px12); if (x) return x; break; }
    case 13: { const lv_font_t *x = SLOT(&z3_px13); if (x) return x; break; }
    case 14: { const lv_font_t *x = SLOT(&z3_px14); if (x) return x; break; }
    case 18: { const lv_font_t *x = SLOT(&z3_px18); if (x) return x; break; }
    case 20: { const lv_font_t *x = SLOT(&z3_px20); if (x) return x; break; }
    case 24: { const lv_font_t *x = SLOT(&z3_px24); if (x) return x; break; }
    case 34: { const lv_font_t *x = SLOT(&z3_px34); if (x) return x; break; }
    default: break;
    }
#undef SLOT
    return &lv_font_montserrat_14;
}

extern z3_i18n *z3_ui_host_i18n(void) __attribute__((weak));
static z3_i18n *ring_i18n(void) { return z3_ui_host_i18n ? z3_ui_host_i18n() : NULL; }

static const char *tr(const ring *c, const char *key, const char *zh)
{
    return z3_tr(c ? c->i18n : NULL, key, zh);
}

static uint32_t c565_to_888(uint16_t v)
{
    return (uint32_t)((((v >> 11) & 31u) * 255u / 31u) << 16)
         | ((((v >> 5) & 63u) * 255u / 63u) << 8)
         | (((v & 31u) * 255u / 31u));
}

/* Zeroed slots fall back to a dark palette; the host always pushes a real
 * palette right after mount, so the default only shows during construction. */
static lv_color_t theme_color(const ring *c, unsigned slot)
{
    static const uint16_t dark[5] = {0x1082, 0x1A2B, 0xE71C, 0x4DFB, 0x52CC};
    uint16_t v = (c && c->theme[slot]) ? c->theme[slot] : dark[slot];
    return lv_color_hex(c565_to_888(v));
}

static unsigned accent_luma(const ring *c)
{
    uint32_t rgb = c565_to_888(c->theme[TH_ACCENT]);
    return (unsigned)(((rgb >> 16) & 255u) * 77u + ((rgb >> 8) & 255u) * 150u +
                      (rgb & 255u) * 29u) >> 8;
}

static bool is_sensor_domain(const ring *c)
{
    return !strcmp(c->domain, "sensor");
}

/* ---- snapshot parsing ------------------------------------------------------ */

static double num(const z3_resource *r, const char *key, double fallback)
{
    const z3_value *v = z3_resource_field(r, key);
    if (!v) return fallback;
    if (v->kind == Z3_V_INT) return (double)v->as.i;
    if (v->kind == Z3_V_REAL) return v->as.real;
    return fallback;
}

static const char *text(const z3_resource *r, const char *key)
{
    const z3_value *v = z3_resource_field(r, key);
    return v && v->kind == Z3_V_STRING ? v->as.text : "";
}

static bool spec_range(const z3_resource *r, const char *action, double *lo, double *hi)
{
    const z3_action_spec *a = z3_resource_action(r, action);
    if (!a || !a->has_range || a->max <= a->min) return false;
    *lo = a->min;
    *hi = a->max;
    return true;
}

static void format_reading(char *out, size_t cap, double value)
{
    if (value == floor(value)) snprintf(out, cap, "%.0f", value);
    else snprintf(out, cap, "%.1f", value);
}

static const char *state_display(const ring *c, const char *raw)
{
    static const struct { const char *raw, *key, *zh; } states[] = {
        {"on", "plugin.entity-ui-ring.state.on", "已开启"},
        {"off", "plugin.entity-ui-ring.state.off", "已关闭"},
        {"open", "plugin.entity-ui-ring.state.open", "已打开"},
        {"closed", "plugin.entity-ui-ring.state.closed", "已关闭"},
        {"opening", "plugin.entity-ui-ring.state.opening", "打开中"},
        {"closing", "plugin.entity-ui-ring.state.closing", "关闭中"},
        {"stopped", "plugin.entity-ui-ring.state.stopped", "已停止"},
        {"cool", "plugin.entity-ui-ring.state.cool", "制冷"},
        {"heat", "plugin.entity-ui-ring.state.heat", "制热"},
        {"auto", "plugin.entity-ui-ring.state.auto", "自动"},
        {"dry", "plugin.entity-ui-ring.state.dry", "除湿"},
        {"fan_only", "plugin.entity-ui-ring.state.fan_only", "送风"},
        {"idle", "plugin.entity-ui-ring.state.idle", "待机"},
    };
    if (raw && *raw)
        for (size_t i = 0; i < sizeof states / sizeof states[0]; i++)
            if (!strcmp(raw, states[i].raw)) return tr(c, states[i].key, states[i].zh);
    return raw;
}

static bool switch_power(const z3_resource *r, const char *state_text, bool *known)
{
    const z3_value *v = z3_resource_field(r, "power");
    if (v && v->kind == Z3_V_BOOL) { *known = true; return v->as.b; }
    if (state_text[0]) { *known = true; return !strcmp(state_text, "on"); }
    *known = false;
    return false;
}

static double clamp_pct(double pct)
{
    if (pct < 0) return 0;
    if (pct > 100) return 100;
    return pct;
}

static void parse_snapshot(ring *c, const z3_resource *r)
{
    c->online = r && (r->quality == Z3_VALID ||
                      (r->quality == Z3_STALE &&
                       (is_sensor_domain(c) || !strcmp(c->domain, "binary_sensor"))));
    c->stale = c->online && r && r->quality == Z3_STALE;
    c->value_text[0] = c->unit_text[0] = c->status_text[0] = 0;
    c->pct_known = false;
    c->on_like = false;
    c->can_power = c->can_brightness = c->can_target = c->can_fan = c->can_cover = false;
    if (r) snprintf(c->name, sizeof c->name, "%.80s", r->name);
    if (!c->online) return;

    const char *state = text(r, "state_text");
    bool is_switch = !strcmp(c->domain, "switch") || !strcmp(c->domain, "input_boolean");
    bool is_light = !strcmp(c->domain, "light");
    bool is_binary = !strcmp(c->domain, "binary_sensor");
    bool is_climate = !strcmp(c->domain, "climate");
    bool is_cover = !strcmp(c->domain, "cover");
    bool is_fan = !strcmp(c->domain, "fan");

    if (c->stale) snprintf(c->status_text, sizeof c->status_text, "%s",
                           tr(c, "plugin.entity-ui-ring.status.stale", "数据过期"));

    if (is_switch || is_light || is_binary || is_fan) {
        c->power = switch_power(r, state, &c->power_known);
        c->on_like = c->power;
    }
    c->can_power = is_switch || is_light || is_fan
        ? z3_resource_action(r, "set_power") != NULL : false;

    if (is_switch || is_binary) {
        snprintf(c->status_text, sizeof c->status_text, "%.64s", state_display(c, state));
        c->pct_known = c->power_known;
        c->pct = c->power ? 100.0 : 0.0;
        return;
    }
    if (is_light) {
        double lo, hi;
        bool ranged = spec_range(r, "set_brightness", &lo, &hi);
        if (!ranged) { lo = 0; hi = 255; }
        double raw = num(r, "brightness", NAN);
        if (isfinite(raw)) {
            if (!ranged && raw > 0 && raw <= 100) { lo = 0; hi = 100; }
            double span = hi - lo;
            c->pct = clamp_pct(span > 0 ? (raw - lo) / span * 100.0 : 0);
            c->pct_known = true;
        }
        c->can_brightness = ranged && c->pct_known;
        c->bright_lo = lo;
        c->bright_hi = hi;
        snprintf(c->status_text, sizeof c->status_text, "%.64s", state_display(c, state));
        if (c->power && c->pct_known)
            snprintf(c->value_text, sizeof c->value_text, "%.0f%%", c->pct);
        return;
    }
    if (is_sensor_domain(c)) {
        double value = num(r, "value", NAN);
        const char *unit = text(r, "unit");
        if (isfinite(value)) {
            format_reading(c->value_text, sizeof c->value_text, value);
            snprintf(c->unit_text, sizeof c->unit_text, "%.*s",
                     (int)sizeof c->unit_text - 1, unit);
        } else if (state[0] && strcmp(state, "unavailable") && strcmp(state, "unknown")) {
            snprintf(c->value_text, sizeof c->value_text, "%.80s", state_display(c, state));
        }
        return;
    }
    if (is_climate) {
        double lo, hi;
        bool ranged = spec_range(r, "set_temperature", &lo, &hi) &&
                      lo < 60 && hi <= 120;
        double target = num(r, "target_temperature", NAN);
        if (!isfinite(target)) target = num(r, "target_temperature_low", NAN);
        c->target_step = num(r, "temperature_step", 0.5);
        if (!(c->target_step > 0)) c->target_step = 0.5;
        double current = num(r, "current_temperature", NAN);
        bool current_known = isfinite(current);
        if (ranged && isfinite(target) && target >= lo && target <= hi) {
            c->can_target = true;
            c->target_lo = lo;
            c->target_hi = hi;
            c->target_value = target;
            c->pct = clamp_pct((target - lo) / (hi - lo) * 100.0);
            c->pct_known = true;
            c->on_like = strcmp(state, "off") != 0;
        }
        if (isfinite(target)) {
            format_reading(c->value_text, sizeof c->value_text, target);
            strncat(c->value_text, "°", sizeof c->value_text - strlen(c->value_text) - 1);
        } else {
            snprintf(c->value_text, sizeof c->value_text, "--");
        }
        if (current_known) {
            char line[64];
            format_reading(line, sizeof line, current);
            snprintf(c->status_text, sizeof c->status_text, "%.60s %.32s°",
                     state_display(c, state), line);
        } else {
            snprintf(c->status_text, sizeof c->status_text, "%.64s", state_display(c, state));
        }
        return;
    }
    if (is_cover) {
        double position = num(r, "position", NAN);
        if (!isfinite(position)) {
            if (!strcmp(state, "open")) position = 100;
            else if (!strcmp(state, "closed")) position = 0;
        }
        if (isfinite(position) && position >= 0 && position <= 100) {
            c->pct = position;
            c->pct_known = true;
            c->on_like = true;
        }
        c->can_cover = z3_resource_action(r, "set_cover_position") != NULL ||
                       z3_resource_action(r, "stop_cover") != NULL;
        snprintf(c->status_text, sizeof c->status_text, "%.64s", state_display(c, state));
        if (c->pct_known) snprintf(c->value_text, sizeof c->value_text, "%.0f%%", c->pct);
        return;
    }
    if (is_fan) {
        double lo, hi;
        bool ranged = spec_range(r, "set_fan_percent", &lo, &hi);
        if (!ranged) { lo = 0; hi = 100; }
        double raw = num(r, "fan_percent", NAN);
        if (!isfinite(raw)) raw = num(r, "percentage", NAN);
        if (isfinite(raw)) {
            double span = hi - lo;
            c->pct = clamp_pct(span > 0 ? (raw - lo) / span * 100.0 : 0);
            c->pct_known = true;
            c->on_like = c->power || !c->power_known;
        }
        c->can_fan = ranged && c->pct_known && z3_resource_action(r, "set_fan_percent") != NULL;
        c->fan_lo = lo;
        c->fan_hi = hi;
        snprintf(c->status_text, sizeof c->status_text, "%.64s", state_display(c, state));
        if (c->pct_known && (c->power || !c->power_known))
            snprintf(c->value_text, sizeof c->value_text, "%.0f%%", c->pct);
        return;
    }
}

/* ---- actions ---------------------------------------------------------------- */

#define HINT_MS 1800u
static void hint_tick(lv_timer_t *t)
{
    ring *c = lv_timer_get_user_data(t);
    if (!c || lv_tick_elaps(c->hint_at) < HINT_MS) return;
    lv_obj_set_hidden(c->hint, true);
    lv_timer_pause(t);
}

static void hint(ring *c, int rc)
{
    if (!c->root || !lv_obj_is_valid(c->root)) return;
    if (!c->hint) {
        c->hint = lv_label_create(c->root);
        lv_obj_remove_style_all(c->hint);
        lv_obj_set_style_bg_color(c->hint, theme_color(c, TH_ACCENT), 0);
        lv_obj_set_style_bg_opa(c->hint, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(c->hint, 8, 0);
        lv_obj_set_style_pad_hor(c->hint, 10, 0);
        lv_obj_set_style_pad_ver(c->hint, 4, 0);
        lv_obj_set_style_text_font(c->hint, ring_font(c, 12, 0), 0);
        lv_obj_set_style_text_color(c->hint,
            accent_luma(c) > 140 ? lv_color_black() : lv_color_white(), 0);
        lv_obj_set_hidden(c->hint, true);
        c->hint_timer = lv_timer_create(hint_tick, 200, c);
    }
    static const struct { int rc; const char *key, *zh; } texts[] = {
        {Z3_OFFLINE, "plugin.entity-ui-ring.card.offline", "设备离线，操作未发送"},
        {Z3_CONFLICT, "plugin.entity-ui-ring.card.stale", "状态已变化，请重试"},
        {Z3_LIMIT, "plugin.entity-ui-ring.card.busy", "操作太频繁，请稍后"},
    };
    const char *message = tr(c, "plugin.entity-ui-ring.card.rejected", "操作未接受");
    for (size_t i = 0; i < sizeof texts / sizeof texts[0]; i++)
        if (texts[i].rc == rc) { message = tr(c, texts[i].key, texts[i].zh); break; }
    lv_label_set_text(c->hint, message);
    lv_obj_set_hidden(c->hint, false);
    lv_obj_align(c->hint, LV_ALIGN_TOP_MID, 0, 6);
    lv_obj_move_foreground(c->hint);
    c->hint_at = lv_tick_get();
    lv_timer_resume(c->hint_timer);
}

static void send_action(ring *c, const char *action, z3_value *v)
{
    if (!c->host || !c->visible) return;
    if (!c->online) { hint(c, Z3_OFFLINE); return; }
    uint64_t task = 0;
    int rc = z3_widget_action(c->host, action, v, &task);
    if (rc) hint(c, rc);
}

static void fire_toggle(ring *c)
{
    if (!c->can_power) {
        if (c->host) z3_widget_request_detail(c->host);
        return;
    }
    z3_value v = {.kind = Z3_V_BOOL, .as.b = !c->power};
    send_action(c, "set_power", &v);
}

static void on_root_click(lv_event_t *e)
{
    ring *c = lv_event_get_user_data(e);
    if (!c || !c->visible) return;
    /* Controllable cards toggle; read-only and modal-heavy domains open the
     * entity detail instead. */
    if (!strcmp(c->domain, "switch") || !strcmp(c->domain, "input_boolean") ||
        !strcmp(c->domain, "light") || !strcmp(c->domain, "fan")) {
        fire_toggle(c);
    } else if (c->host) {
        z3_widget_request_detail(c->host);
    }
}

/* ---- rich controls ----------------------------------------------------------- */

static void quiet_button(ring *c, lv_obj_t *btn, const char *label)
{
    lv_obj_t *text = lv_obj_get_child(btn, 0);
    if (!text) {
        text = lv_label_create(btn);
        lv_obj_center(text);
    }
    lv_label_set_text(text, label);
    lv_obj_set_style_text_font(text, ring_font(c, 13, 0), 0);
    lv_obj_set_style_text_color(text, theme_color(c, TH_TEXT), 0);
    lv_obj_set_style_bg_color(btn, theme_color(c, TH_MUTED), 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_40, 0);
    lv_obj_set_style_bg_color(btn, theme_color(c, TH_ACCENT), LV_STATE_PRESSED);
    lv_obj_set_style_radius(btn, 10, 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
}

static void slider_send(lv_event_t *e)
{
    ring *c = lv_event_get_user_data(e);
    if (!c || !c->can_brightness || !c->slider) return;
    double span = c->bright_hi - c->bright_lo;
    double raw = c->bright_lo + (double)lv_slider_get_value(c->slider) / 100.0 * span;
    z3_value v = {.kind = Z3_V_INT, .as.i = (int64_t)(raw + 0.5)};
    send_action(c, "set_brightness", &v);
}

static void slider_moved(lv_event_t *e)
{
    ring *c = lv_event_get_user_data(e);
    if (!c || !c->slider || !c->power) return;
    snprintf(c->value_text, sizeof c->value_text, "%d%%", lv_slider_get_value(c->slider));
    lv_label_set_text(c->value_label, c->value_text);
}

static void climate_step(ring *c, double delta)
{
    if (!c->can_target || !(c->target_step > 0)) return;
    double next = c->target_value + delta * c->target_step;
    if (next < c->target_lo - 1e-6 || next > c->target_hi + 1e-6) return;
    z3_value v = {.kind = Z3_V_REAL, .as.real = next};
    send_action(c, "set_temperature", &v);
}

static void fan_step(ring *c, int delta_pct)
{
    if (!c->can_fan) return;
    double span = c->fan_hi - c->fan_lo;
    double raw = c->fan_lo + (c->pct + delta_pct) / 100.0 * span;
    if (raw < c->fan_lo) raw = c->fan_lo;
    if (raw > c->fan_hi) raw = c->fan_hi;
    z3_value v = {.kind = Z3_V_INT, .as.i = (int64_t)(raw + 0.5)};
    send_action(c, "set_fan_percent", &v);
}

static void minus_click(lv_event_t *e)
{
    ring *c = lv_event_get_user_data(e);
    if (!c || !c->visible || !c->online) return;
    if (!strcmp(c->domain, "climate")) climate_step(c, -1);
    else if (!strcmp(c->domain, "fan")) fan_step(c, -10);
}

static void plus_click(lv_event_t *e)
{
    ring *c = lv_event_get_user_data(e);
    if (!c || !c->visible || !c->online) return;
    if (!strcmp(c->domain, "climate")) climate_step(c, 1);
    else if (!strcmp(c->domain, "fan")) fan_step(c, 10);
}

static void cover_click(lv_event_t *e)
{
    ring *c = lv_event_get_user_data(e);
    if (!c || !c->visible || !c->online) return;
    const char *name = lv_obj_get_name(lv_event_get_target(e));
    if (!strcmp(name, "open")) {
        z3_value v = {.kind = Z3_V_INT, .as.i = 100};
        send_action(c, "set_cover_position", &v);
    } else if (!strcmp(name, "close")) {
        z3_value v = {.kind = Z3_V_INT, .as.i = 0};
        send_action(c, "set_cover_position", &v);
    } else if (!strcmp(name, "stop")) {
        z3_value v = {.kind = Z3_V_NULL};
        send_action(c, "stop_cover", &v);
    }
}

static unsigned controls_for(const ring *c)
{
    if (!c->rich || !c->online) return CTRL_NONE;
    if (!strcmp(c->domain, "light")) return c->can_brightness ? CTRL_SLIDER : CTRL_NONE;
    if (!strcmp(c->domain, "climate")) return c->can_target ? CTRL_STEPS : CTRL_NONE;
    if (!strcmp(c->domain, "fan")) return c->can_fan ? CTRL_STEPS : CTRL_NONE;
    if (!strcmp(c->domain, "cover")) return c->can_cover ? CTRL_COVER : CTRL_NONE;
    return CTRL_NONE;
}

static void build_controls(ring *c, unsigned mask)
{
    lv_obj_set_hidden(c->controls, mask == CTRL_NONE);
    if (c->controls_mask == mask) return;
    lv_obj_clean(c->controls);
    c->slider = c->minus = c->plus = NULL;
    c->controls_mask = mask;
    if (mask == CTRL_NONE) return;
    if (mask & CTRL_SLIDER) {
        c->slider = lv_slider_create(c->controls);
        lv_obj_set_width(c->slider, LV_PCT(100));
        lv_slider_set_range(c->slider, 0, 100);
        lv_obj_set_style_bg_color(c->slider, theme_color(c, TH_MUTED), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(c->slider, LV_OPA_40, LV_PART_MAIN);
        lv_obj_set_style_bg_color(c->slider, theme_color(c, TH_ACCENT), LV_PART_INDICATOR);
        lv_obj_set_style_bg_color(c->slider, theme_color(c, TH_ACCENT), LV_PART_KNOB);
        lv_obj_set_style_pad_all(c->slider, 5, LV_PART_KNOB);
        lv_obj_add_event_cb(c->slider, slider_moved, LV_EVENT_VALUE_CHANGED, c);
        lv_obj_add_event_cb(c->slider, slider_send, LV_EVENT_RELEASED, c);
    } else if (mask & CTRL_STEPS) {
        lv_obj_t *row = lv_obj_create(c->controls);
        lv_obj_remove_style_all(row);
        lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);
        c->minus = lv_button_create(row);
        lv_obj_set_size(c->minus, 44, 40);
        quiet_button(c, c->minus, "−");
        lv_obj_add_event_cb(c->minus, minus_click, LV_EVENT_CLICKED, c);
        c->plus = lv_button_create(row);
        lv_obj_set_size(c->plus, 44, 40);
        quiet_button(c, c->plus, "+");
        lv_obj_add_event_cb(c->plus, plus_click, LV_EVENT_CLICKED, c);
    } else if (mask & CTRL_COVER) {
        lv_obj_t *row = lv_obj_create(c->controls);
        lv_obj_remove_style_all(row);
        lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);
        static const struct { const char *name, *key, *zh; } buttons[] = {
            {"open", "plugin.entity-ui-ring.state.open", "打开"},
            {"stop", "plugin.entity-ui-ring.button.stop", "停止"},
            {"close", "plugin.entity-ui-ring.state.closed", "关闭"},
        };
        for (size_t i = 0; i < 3; i++) {
            lv_obj_t *b = lv_button_create(row);
            lv_obj_set_name(b, buttons[i].name);
            lv_obj_set_size(b, 58, 38);
            quiet_button(c, b, tr(c, buttons[i].key, buttons[i].zh));
            lv_obj_add_event_cb(b, cover_click, LV_EVENT_CLICKED, c);
        }
    }
}

/* ---- layout ------------------------------------------------------------------- */

static void layout(ring *c)
{
    if (!c->root) return;
    const int w = c->w, h = c->h;
    if (w <= 0 || h <= 0) return;
    /* Three modes on the real grid (1 cell ≈ 106 px):
     * compact < 192; stacked rich (≈2×2, ring top + panel below); side-by-side
     * rich (wide, ≥340 px: ring left + panel right). */
    bool rich = w >= 192 && h >= 192;
    bool side = rich && w >= 340;
    if (rich != c->rich) {
        c->rich = rich;
        c->controls_mask = 0; /* rebuild controls for the new mode */
    }
    bool sensor_like = is_sensor_domain(c);
    int arc_width = 0;
    if (rich && side) {
        int ring_side = sensor_like ? 0 : h - 28;
        if (!sensor_like) {
            arc_width = 10;
            lv_obj_set_pos(c->arc, 14, 14);
            lv_obj_set_size(c->arc, ring_side, ring_side);
            int pad = arc_width + 8;
            lv_obj_set_pos(c->center, 14 + pad, 14 + pad);
            lv_obj_set_size(c->center, ring_side - 2 * pad, ring_side - 2 * pad);
        } else {
            lv_obj_set_pos(c->center, 14, 14);
            lv_obj_set_size(c->center, w - 28, h - 28);
        }
        int panel_x = sensor_like ? 14 : 14 + ring_side + 16;
        int panel_w = w - panel_x - 14;
        lv_obj_set_pos(c->panel, panel_x, 14);
        lv_obj_set_size(c->panel, panel_w, h - 28);
        lv_obj_set_width(c->name_label, panel_w);
        lv_obj_set_style_text_font(c->name_label, ring_font(c, 18, 1), 0);
        lv_obj_align(c->name_label, LV_ALIGN_TOP_LEFT, 0, 0);
        lv_obj_set_width(c->panel_status, panel_w);
        lv_obj_set_style_text_font(c->panel_status, ring_font(c, 13, 0), 0);
        lv_obj_align(c->panel_status, LV_ALIGN_TOP_LEFT, 0, 26);
        lv_obj_set_width(c->controls, panel_w);
        lv_obj_set_height(c->controls, LV_SIZE_CONTENT);
        lv_obj_align(c->controls, LV_ALIGN_BOTTOM_MID, 0, 0);
        lv_obj_set_style_text_font(c->value_label, ring_font(c, 24, 1), 0);
        lv_obj_set_style_text_font(c->status_label, ring_font(c, 12, 0), 0);
        lv_obj_set_hidden(c->panel, false);
        lv_obj_set_hidden(c->name_label, false);
        lv_obj_set_hidden(c->panel_status, false);
    } else if (rich) {
        int ring_side = sensor_like ? 0 : w - 24;
        if (ring_side > h - 96) ring_side = h - 96;
        if (!sensor_like) {
            if (ring_side < 96) ring_side = 96;
            if (ring_side > 176) ring_side = 176;
            arc_width = 9;
            lv_obj_set_pos(c->arc, (w - ring_side) / 2, 6);
            lv_obj_set_size(c->arc, ring_side, ring_side);
            int pad = arc_width + 8;
            lv_obj_set_pos(c->center, (w - ring_side) / 2 + pad, 6 + pad);
            lv_obj_set_size(c->center, ring_side - 2 * pad, ring_side - 2 * pad);
        } else {
            lv_obj_set_pos(c->center, 10, 8);
            lv_obj_set_size(c->center, w - 20, h - 78);
        }
        int band = sensor_like ? h - 64 : 6 + ring_side + 4;
        lv_obj_set_pos(c->panel, 10, band);
        lv_obj_set_size(c->panel, w - 20, h - band - 6);
        int panel_w = w - 20;
        lv_obj_set_width(c->name_label, panel_w);
        lv_obj_set_style_text_font(c->name_label, ring_font(c, 14, 1), 0);
        lv_obj_align(c->name_label, LV_ALIGN_TOP_MID, 0, 0);
        lv_obj_set_width(c->panel_status, panel_w);
        lv_obj_set_style_text_font(c->panel_status, ring_font(c, 12, 0), 0);
        lv_obj_align(c->panel_status, LV_ALIGN_TOP_MID, 0, 22);
        lv_obj_set_width(c->controls, panel_w);
        lv_obj_set_height(c->controls, LV_SIZE_CONTENT);
        lv_obj_align(c->controls, LV_ALIGN_BOTTOM_MID, 0, -2);
        lv_obj_set_style_text_font(c->value_label, ring_font(c, 24, 1), 0);
        lv_obj_set_style_text_font(c->status_label, ring_font(c, 12, 0), 0);
        lv_obj_set_hidden(c->panel, false);
        lv_obj_set_hidden(c->name_label, false);
        lv_obj_set_hidden(c->panel_status, false);
    } else {
        int side = (w < h ? w : h) - 4;
        if (side < 40) side = w < h ? w : h;
        if (!sensor_like) {
            arc_width = side >= 90 ? 8 : 6;
            lv_obj_set_pos(c->arc, (w - side) / 2, (h - side - 12) / 2 - 2);
            lv_obj_set_size(c->arc, side, side);
            int pad = arc_width + 6;
            lv_obj_set_pos(c->center, (w - side) / 2 + pad, (h - side - 12) / 2 - 2 + pad);
            lv_obj_set_size(c->center, side - 2 * pad, side - 2 * pad);
        } else {
            lv_obj_set_pos(c->center, 4, 2);
            lv_obj_set_size(c->center, w - 8, h - 24);
        }
        lv_obj_set_style_text_font(c->name_label, ring_font(c, 11, 0), 0);
        lv_obj_set_width(c->name_label, w - 16);
        lv_obj_align(c->name_label, LV_ALIGN_BOTTOM_MID, 0, -2);
        lv_obj_set_style_text_font(c->value_label, ring_font(c, 20, 1), 0);
        lv_obj_set_style_text_font(c->status_label, ring_font(c, 12, 0), 0);
        lv_obj_set_hidden(c->panel, true);
        lv_obj_set_hidden(c->name_label, w >= 72 && h >= 72);
    }
    lv_obj_set_style_arc_width(c->arc, arc_width ? arc_width : 8, LV_PART_MAIN);
    lv_obj_set_style_arc_width(c->arc, arc_width ? arc_width : 8, LV_PART_INDICATOR);
    lv_obj_set_hidden(c->arc, sensor_like);
    lv_obj_set_hidden(c->status_label, c->rich);
}

/* ---- widget application --------------------------------------------------------- */

static void apply_icon(ring *c)
{
    if (!c->icon) return;
    const void *src = NULL;
    for (size_t i = 0; i < RING_FACTORY_COUNT && !src; i++)
        if (!strcmp(ring_decls[i].domain, c->domain) && c->host)
            src = z3_widget_icon(c->host, ring_decls[i].icon, c->on_like);
    /* lv_image_set_src always invalidates and re-reads the header, so only
     * call it when the resolved source really changed. */
    if (src) {
        if (src != c->icon_src) {
            lv_image_set_src(c->icon, src);
            c->icon_src = src;
        }
        lv_obj_set_hidden(c->icon, false);
    } else {
        c->icon_src = NULL;
        lv_obj_set_hidden(c->icon, true);
    }
}

/* lv_obj_set_style_* invalidates twice per call with no same-value check in
 * LVGL 9.6; updates run on every resource push, so compare before set. */
static void arc_color_if_changed(lv_obj_t *arc, lv_color_t color, lv_part_t part)
{
    if (!lv_color_eq(lv_obj_get_style_arc_color(arc, part), color))
        lv_obj_set_style_arc_color(arc, color, part);
}
static void arc_opa_if_changed(lv_obj_t *arc, lv_opa_t opa, lv_part_t part)
{
    if (lv_obj_get_style_arc_opa(arc, part) != opa)
        lv_obj_set_style_arc_opa(arc, opa, part);
}
static void arc_rounded_if_changed(lv_obj_t *arc, bool en, lv_part_t part)
{
    if (lv_obj_get_style_arc_rounded(arc, part) != en)
        lv_obj_set_style_arc_rounded(arc, en, part);
}

static void apply_arc(ring *c)
{
    if (!c->online) {
        lv_arc_set_value(c->arc, 0); /* short-circuits on the same value */
        arc_color_if_changed(c->arc, theme_color(c, TH_MUTED), LV_PART_MAIN);
        arc_opa_if_changed(c->arc, LV_OPA_30, LV_PART_MAIN);
        arc_color_if_changed(c->arc, theme_color(c, TH_MUTED), LV_PART_INDICATOR);
        return;
    }
    int v = c->pct_known ? (int)(c->pct + 0.5) : 0;
    if (!c->on_like) v = 0;
    if (v < 0) v = 0;
    if (v > 100) v = 100;
    lv_arc_set_value(c->arc, v);
    arc_color_if_changed(c->arc, theme_color(c, TH_MUTED), LV_PART_MAIN);
    arc_opa_if_changed(c->arc, LV_OPA_30, LV_PART_MAIN);
    arc_color_if_changed(c->arc, theme_color(c, TH_ACCENT), LV_PART_INDICATOR);
    arc_opa_if_changed(c->arc, c->on_like ? LV_OPA_COVER : LV_OPA_70, LV_PART_INDICATOR);
    arc_rounded_if_changed(c->arc, true, LV_PART_INDICATOR);
    arc_rounded_if_changed(c->arc, true, LV_PART_MAIN);
}

static void apply_state(ring *c)
{
    const char *status = c->status_text;
    char offline[96];
    if (!c->online) {
        snprintf(offline, sizeof offline, "%s",
                 tr(c, "plugin.entity-ui-ring.status.offline", "离线"));
        status = offline;
    }
    const char *value = c->value_text[0] ? c->value_text : " ";
    if (!c->online) value = "--";
    lv_label_set_text(c->status_label, status);
    lv_label_set_text(c->panel_status, status);
    lv_label_set_text(c->value_label, value);
    lv_label_set_text(c->unit_label, c->online ? c->unit_text : "");
    const char *name = c->name;
    lv_label_set_text(c->name_label, name[0] ? name : " ");

    /* Same-value guards: text_color/opa style setters have no short path in
     * LVGL 9.6 and each set invalidates twice. */
    if (!lv_color_eq(lv_obj_get_style_text_color(c->value_label, 0), theme_color(c, TH_TEXT)))
        lv_obj_set_style_text_color(c->value_label, theme_color(c, TH_TEXT), 0);
    if (!lv_color_eq(lv_obj_get_style_text_color(c->status_label, 0), theme_color(c, TH_MUTED)))
        lv_obj_set_style_text_color(c->status_label, theme_color(c, TH_MUTED), 0);
    if (!lv_color_eq(lv_obj_get_style_text_color(c->panel_status, 0), theme_color(c, TH_MUTED)))
        lv_obj_set_style_text_color(c->panel_status, theme_color(c, TH_MUTED), 0);
    if (!lv_color_eq(lv_obj_get_style_text_color(c->unit_label, 0), theme_color(c, TH_MUTED)))
        lv_obj_set_style_text_color(c->unit_label, theme_color(c, TH_MUTED), 0);
    if (!lv_color_eq(lv_obj_get_style_text_color(c->name_label, 0),
                     theme_color(c, c->online ? TH_TEXT : TH_MUTED)))
        lv_obj_set_style_text_color(c->name_label,
            theme_color(c, c->online ? TH_TEXT : TH_MUTED), 0);
    if (lv_obj_get_style_opa(c->card_face, 0) != (lv_opa_t)(c->online ? LV_OPA_COVER : LV_OPA_60))
        lv_obj_set_style_opa(c->card_face, c->online ? LV_OPA_COVER : LV_OPA_60, 0);

    apply_arc(c);
    apply_icon(c);

    unsigned mask = controls_for(c);
    build_controls(c, mask);
    if (c->slider && c->pct_known)
        lv_slider_set_value(c->slider, (int)(c->pct + 0.5), LV_ANIM_OFF);
}

/* ---- lifecycle -------------------------------------------------------------------- */

static int create_common(z3_widget *w, void *parent, void **out, const char *domain)
{
    if (!parent || !out) return Z3_INVALID;
    ring *c = calloc(1, sizeof *c);
    if (!c) return Z3_FAILED;
    c->host = w;
    snprintf(c->domain, sizeof c->domain, "%.20s", domain);
    c->i18n = ring_i18n();
    c->visible = true;
    /* Dark defaults until the host pushes its palette. */
    c->theme[TH_BACKGROUND] = 0x1082;
    c->theme[TH_CARD] = 0x1A2B;
    c->theme[TH_TEXT] = 0xE71C;
    c->theme[TH_ACCENT] = 0x4DFB;
    c->theme[TH_MUTED] = 0x52CC;

    c->root = lv_obj_create(parent);
    if (!c->root) { free(c); return Z3_FAILED; }
    lv_obj_set_scrollable(c->root, false);
    lv_obj_set_style_pad_all(c->root, 0, 0);
    lv_obj_set_style_border_width(c->root, 0, 0);
    lv_obj_set_style_radius(c->root, 0, 0);
    lv_obj_set_style_bg_opa(c->root, LV_OPA_TRANSP, 0);
    lv_obj_set_clickable(c->root, true);
    lv_obj_add_event_cb(c->root, on_root_click, LV_EVENT_CLICKED, c);

    c->card_face = lv_obj_create(c->root);
    lv_obj_remove_style_all(c->card_face);
    lv_obj_set_style_bg_color(c->card_face, theme_color(c, TH_CARD), 0);
    lv_obj_set_style_bg_opa(c->card_face, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(c->card_face, 14, 0);
    lv_obj_set_size(c->card_face, LV_PCT(100), LV_PCT(100));

    c->arc = lv_arc_create(c->root);
    lv_arc_set_rotation(c->arc, 135);
    lv_arc_set_bg_angles(c->arc, 0, 270);
    lv_arc_set_range(c->arc, 0, 100);
    lv_arc_set_value(c->arc, 0);
    lv_obj_set_clickable(c->arc, false);
    lv_obj_set_style_pad_all(c->arc, 0, 0);
    lv_obj_set_style_bg_opa(c->arc, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_arc_opa(c->arc, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_set_style_bg_opa(c->arc, LV_OPA_TRANSP, LV_PART_KNOB);

    c->center = lv_obj_create(c->root);
    lv_obj_remove_style_all(c->center);
    lv_obj_set_scrollable(c->center, false);
    lv_obj_set_flex_flow(c->center, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(c->center, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(c->center, 2, 0);

    c->icon = lv_image_create(c->center);
    c->value_label = lv_label_create(c->center);
    lv_label_set_long_mode(c->value_label, LV_LABEL_LONG_DOT);
    c->unit_label = lv_label_create(c->center);
    c->status_label = lv_label_create(c->center);
    lv_label_set_long_mode(c->status_label, LV_LABEL_LONG_DOT);

    c->panel = lv_obj_create(c->root);
    lv_obj_remove_style_all(c->panel);
    lv_obj_set_scrollable(c->panel, false);

    c->name_label = lv_label_create(c->panel);
    lv_label_set_long_mode(c->name_label, LV_LABEL_LONG_DOT);
    c->panel_status = lv_label_create(c->panel);
    lv_label_set_long_mode(c->panel_status, LV_LABEL_LONG_DOT);
    c->controls = lv_obj_create(c->panel);
    lv_obj_remove_style_all(c->controls);
    lv_obj_set_scrollable(c->controls, false);

    *out = c;
    return Z3_OK;
}

#define RING_DEFINE(n) \
    static int create_##n(z3_widget *w, void *p, void **out) \
    { return create_common(w, p, out, #n); }
RING_DEFINE(switch)
RING_DEFINE(input_boolean)
RING_DEFINE(light)
RING_DEFINE(sensor)
RING_DEFINE(binary_sensor)
RING_DEFINE(climate)
RING_DEFINE(cover)
RING_DEFINE(fan)
#undef RING_DEFINE

static void resize(void *p, const z3_rect *rect)
{
    ring *c = p;
    if (!c || !rect) return;
    c->w = rect->width;
    c->h = rect->height;
    lv_obj_set_pos(c->root, rect->x, rect->y);
    lv_obj_set_size(c->root, rect->width, rect->height);
    layout(c);
}

static void update(void *p, const z3_resource *resource)
{
    ring *c = p;
    if (!c) return;
    /* layout() is geometry-only (w/h/domain); it runs on resize() and theme()
     * — resource pushes replay only parsed state, so unchanged cards cost
     * label short-circuits instead of a full geometry+style re-apply. */
    parse_snapshot(c, resource);
    apply_state(c);
}

static void theme(void *p, const z3_theme *t)
{
    ring *c = p;
    if (!c || !t) return;
    /* An all-black palette is indistinguishable from the zeroed default; any
     * real palette carries at least one non-zero slot, so OR-detect it. */
    if (t->background | t->card | t->text | t->accent | t->disabled) {
        c->theme[TH_BACKGROUND] = t->background;
        c->theme[TH_CARD] = t->card;
        c->theme[TH_TEXT] = t->text;
        c->theme[TH_ACCENT] = t->accent;
        c->theme[TH_MUTED] = t->disabled;
    }
    lv_obj_set_style_bg_color(c->card_face, theme_color(c, TH_CARD), 0);
    layout(c); /* palette change re-runs the geometry/arc-width pass once */
}

static void visible(void *p, bool v)
{
    ring *c = p;
    if (!c) return;
    c->visible = v;
    lv_obj_set_hidden(c->root, !v);
}

static void destroy(void *p)
{
    ring *c = p;
    if (!c) return;
    if (c->hint_timer) lv_timer_delete(c->hint_timer);
    if (c->root && lv_obj_is_valid(c->root)) lv_obj_delete(c->root);
    free(c);
}

static const z3_widget_factory ring_factories[] = {
#define RING_ENTRY(n) \
    {Z3_SDK_V2, "ring." #n, "lvgl9", #n, NULL, create_##n, resize, update, theme, visible, destroy},
    RING_ENTRY(switch)
    RING_ENTRY(input_boolean)
    RING_ENTRY(light)
    RING_ENTRY(sensor)
    RING_ENTRY(binary_sensor)
    RING_ENTRY(climate)
    RING_ENTRY(cover)
    RING_ENTRY(fan)
#undef RING_ENTRY
};

_Static_assert(sizeof ring_factories / sizeof ring_factories[0] == Z3_RING_FACTORY_COUNT,
               "ring factory table must match the declared factory count");
_Static_assert(RING_FACTORY_COUNT == Z3_RING_FACTORY_COUNT,
               "descriptor table must match the declared factory count");

const z3_widget_factory *z3_ring_factory_at(size_t ordinal)
{
    return ordinal < RING_FACTORY_COUNT ? &ring_factories[ordinal] : NULL;
}

int z3_ring_factory_metadata(size_t ordinal, z3_widget_metadata *out)
{
    if (ordinal >= RING_FACTORY_COUNT || !out) return Z3_INVALID;
    memset(out, 0, sizeof *out);
    snprintf(out->title, sizeof out->title, "%s", ring_decls[ordinal].title);
    snprintf(out->icon, sizeof out->icon, "%s", ring_decls[ordinal].icon);
    snprintf(out->category, sizeof out->category, "%s", ring_decls[ordinal].category);
    out->regions = Z3_WIDGET_REGION_CONTENT;
    out->mount_kind = Z3_WIDGET_MOUNT_NATIVE;
    out->default_cols = 1;
    out->default_rows = 1;
    return Z3_OK;
}

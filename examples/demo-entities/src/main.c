/* demo-entities：内置演示实体插件（SDK v2 process / z3-config-v1）。
 *
 * 首次安装的默认布局（workspace seed）把本插件发布的实体作为测试卡片的数据源。
 * 平台约定（remote_settings.c decode_depth + native_core.c worker_protocol）：
 * worker 只接受 config 协议、settings 默认值必须 enabled=false（发现期只注册不
 * 启动业务），因此本插件与其他服务插件一样默认关闭，需在设置页启用一次；启用
 * 后实体与漂移数据立即可见，设置页可随时关闭。
 *
 * 实体域与字段/动作名沿用 Home Assistant bridge 的投影约定
 * （plugins/homeassistant/vendor/bridge/bridge_v2.c 的 z3_project），原生实体卡、
 * entity-ui 富卡与 Web 因此按真实集成相同的方式渲染。
 *
 * 数据生成：传感器在 tick 上正弦漂移；可控制实体在 invoke 时更新状态并记账，
 * tick 里发布新状态、上报任务终态（协议要求 complete 经宿主回调，不在 invoke 里）。
 * 不做网络请求，回调都在几十微秒内返回。
 */
#include "z3/plugin.h"
#include <yyjson.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define TWO_PI 6.28318530717958647692

#define ID "demo-entities"
#define ENT_MAX 20u
#define TASK_MAX 16u

/* 设置 schema 线格式：[wire,version,[三语标题],[[key,group,[三语标签],kind,min,max,item_max],...],{默认值}]。
 * enabled 默认 false 是平台硬性约定（decode_depth 校验），启用走设置页。 */
static const char schema[] =
    "[1,1,[\"演示实体\",\"Demo entities\",\"演示實體\"],"
    "[[\"enabled\",\"general\",[\"启用\",\"Enabled\",\"啟用\"],0,0,1,0]],"
    "{\"enabled\":false}]";

static bool run_enabled;

typedef struct {
    z3_resource r;
    /* 传感器漂移参数（仅 sensor 域使用，其余为 0） */
    double base, amp, period, phase, lo, hi;
    bool dirty;
} ent;

static ent ents[ENT_MAX];
static size_t ent_count;
static z3_host host;
static uint64_t tasks[TASK_MAX];
static size_t task_count;
static uint64_t lcg = 0x9E3779B97F4A7C15ull;

/* ---------- 资源构建（域字段/动作名与 bridge_v2.c z3_project 一致） ---------- */

static z3_resource *add(const char *suffix, const char *type, const char *name)
{
    if (ent_count >= ENT_MAX) return NULL;
    ent *e = &ents[ent_count++];
    z3_resource *r = &e->r;
    memset(e, 0, sizeof *e);
    if (snprintf(r->id, sizeof r->id, "%s.%s", ID, suffix) >= (int)sizeof r->id) return NULL;
    if (z3_copy_string(r->type, sizeof r->type, type) ||
        z3_copy_string(r->name, sizeof r->name, name)) return NULL;
    r->quality = Z3_VALID;
    return r;
}

static void field_text(z3_resource *r, const char *key, const char *v)
{
    z3_field *f = &r->fields[r->field_count++];
    z3_copy_string(f->key, sizeof f->key, key);
    f->value.kind = Z3_V_STRING;
    z3_copy_string(f->value.as.text, sizeof f->value.as.text, v);
}

static void field_bool(z3_resource *r, const char *key, bool v)
{
    z3_field *f = &r->fields[r->field_count++];
    z3_copy_string(f->key, sizeof f->key, key);
    f->value.kind = Z3_V_BOOL;
    f->value.as.b = v;
}

static void field_int(z3_resource *r, const char *key, int64_t v)
{
    z3_field *f = &r->fields[r->field_count++];
    z3_copy_string(f->key, sizeof f->key, key);
    f->value.kind = Z3_V_INT;
    f->value.as.i = v;
}

static void field_real(z3_resource *r, const char *key, double v)
{
    z3_field *f = &r->fields[r->field_count++];
    z3_copy_string(f->key, sizeof f->key, key);
    f->value.kind = Z3_V_REAL;
    f->value.as.real = v;
}

static void action_add(z3_resource *r, const char *name, z3_value_kind kind,
                       bool range, double min, double max)
{
    z3_action_spec *a = &r->actions[r->action_count++];
    z3_copy_string(a->name, sizeof a->name, name);
    a->argument = kind;
    a->has_range = range;
    a->min = min;
    a->max = max;
}

static void choice_add(z3_resource *r, size_t action_index,
                       const char *value, const char *label)
{
    z3_choice *c = &r->choices[r->choice_count++];
    c->action_index = (uint8_t)action_index;
    c->enabled = true;
    z3_copy_string(c->value, sizeof c->value, value);
    z3_copy_string(c->label, sizeof c->label, label);
}

static void build_light(const char *suffix, const char *name)
{
    z3_resource *r = add(suffix, "light", name);
    field_text(r, "state_text", "off");
    field_bool(r, "power", false);
    field_int(r, "brightness", 60);
    action_add(r, "set_power", Z3_V_BOOL, false, 0, 0);
    action_add(r, "turn_on", Z3_V_NULL, false, 0, 0);
    action_add(r, "turn_off", Z3_V_NULL, false, 0, 0);
    action_add(r, "set_brightness", Z3_V_INT, true, 0, 100);
}

static void build_switch(const char *suffix, const char *name)
{
    z3_resource *r = add(suffix, "switch", name);
    field_text(r, "state_text", "off");
    field_bool(r, "power", false);
    action_add(r, "set_power", Z3_V_BOOL, false, 0, 0);
    action_add(r, "turn_on", Z3_V_NULL, false, 0, 0);
    action_add(r, "turn_off", Z3_V_NULL, false, 0, 0);
}

static void build_cover(const char *suffix, const char *name)
{
    z3_resource *r = add(suffix, "cover", name);
    field_text(r, "state_text", "closed");
    field_int(r, "position", 0);
    action_add(r, "set_cover_position", Z3_V_INT, true, 0, 100);
    action_add(r, "stop_cover", Z3_V_NULL, false, 0, 0);
}

static void build_climate(const char *suffix, const char *name)
{
    z3_resource *r = add(suffix, "climate", name);
    field_text(r, "state_text", "cool");
    field_bool(r, "power", true);
    field_real(r, "target_temperature", 24.0);
    field_int(r, "current_temperature", 26);
    field_real(r, "temperature_step", 0.5);
    field_text(r, "hvac_mode", "cool");
    action_add(r, "set_power", Z3_V_BOOL, false, 0, 0);
    action_add(r, "set_temperature", Z3_V_REAL, true, 16, 30);
    action_add(r, "set_hvac_mode", Z3_V_STRING, false, 0, 0);
    choice_add(r, 2, "off", "关闭");
    choice_add(r, 2, "cool", "制冷");
    choice_add(r, 2, "heat", "制热");
    choice_add(r, 2, "fan_only", "送风");
}

static void build_fan(const char *suffix, const char *name)
{
    z3_resource *r = add(suffix, "fan", name);
    field_text(r, "state_text", "off");
    field_bool(r, "power", false);
    field_int(r, "fan_percent", 0);
    field_int(r, "fan_step", 25);
    action_add(r, "set_power", Z3_V_BOOL, false, 0, 0);
    action_add(r, "set_fan_percent", Z3_V_INT, true, 0, 100);
}

static void build_sensor(const char *suffix, const char *name, const char *unit,
                         double base, double amp, double period, double phase,
                         double lo, double hi)
{
    z3_resource *r = add(suffix, "sensor", name);
    field_text(r, "state_text", "");
    field_real(r, "value", base);
    field_text(r, "unit", unit);
    ent *e = (ent *)((char *)r - offsetof(ent, r));
    e->base = base;
    e->amp = amp;
    e->period = period;
    e->phase = phase;
    e->lo = lo;
    e->hi = hi;
}

static void build_binary(const char *suffix, const char *name, const char *state)
{
    z3_resource *r = add(suffix, "binary_sensor", name);
    field_text(r, "state_text", state);
}

static void build_lock(const char *suffix, const char *name)
{
    z3_resource *r = add(suffix, "lock", name);
    field_text(r, "state_text", "locked");
    field_bool(r, "code_required", false);
    field_int(r, "lock_action_mask", 3); /* bit0 锁定 bit1 解锁（bridge lock_action 约定） */
    action_add(r, "lock_action", Z3_V_INT, true, 0, 2);
}

static void build_media(const char *suffix, const char *name)
{
    z3_resource *r = add(suffix, "media_player", name);
    field_text(r, "state_text", "paused");
    field_text(r, "media_title", "轻音乐精选");
    field_int(r, "volume", 35);
    action_add(r, "play_pause", Z3_V_NULL, false, 0, 0);
    action_add(r, "set_volume", Z3_V_INT, true, 0, 100);
    action_add(r, "next_track", Z3_V_NULL, false, 0, 0);
    action_add(r, "previous_track", Z3_V_NULL, false, 0, 0);
}

static int build_entities(void)
{
    build_light("light.living", "客厅主灯");
    build_light("light.bedroom", "卧室吊灯");
    build_switch("switch.living_socket", "客厅插座");
    build_switch("switch.bedroom_socket", "卧室插座");
    build_cover("cover.living", "客厅窗帘");
    build_climate("climate.living", "客厅空调");
    build_fan("fan.living", "客厅风扇");
    build_fan("fan.bedroom", "卧室风扇");
    build_sensor("sensor.indoor_temp", "室内温度", "°C", 23.5, 1.6, 600, 0.0, 18, 30);
    build_sensor("sensor.indoor_hum", "室内湿度", "%", 52, 8, 900, 2.1, 30, 70);
    build_sensor("sensor.co2", "二氧化碳", "ppm", 640, 130, 1200, 4.0, 420, 1200);
    build_sensor("sensor.pm25", "PM2.5", "µg/m³", 28, 12, 1500, 1.2, 8, 90);
    build_sensor("sensor.power_meter", "实时功率", "W", 380, 230, 300, 0.5, 40, 1200);
    build_binary("binary_sensor.door", "入户门", "off");
    build_binary("binary_sensor.window", "客厅窗磁", "off");
    build_binary("binary_sensor.motion", "人体感应", "off");
    build_lock("lock.front_door", "入户门锁");
    build_media("media_player.living", "客厅音响");
    build_light("light.media_ambient", "影音灯带");
    build_switch("switch.media_amp", "功放");
    for (size_t i = 0; i < ent_count; ++i)
        if (z3_resource_validate(&ents[i].r)) return Z3_INVALID;
    return ent_count ? Z3_OK : Z3_FAILED;
}

/* ---------- 状态更新 ---------- */

static z3_field *field_of(z3_resource *r, const char *key)
{
    for (size_t i = 0; i < r->field_count; ++i)
        if (!strcmp(r->fields[i].key, key)) return &r->fields[i];
    return NULL;
}

static void set_bool(z3_resource *r, const char *key, bool v)
{
    z3_field *f = field_of(r, key);
    if (f) { f->value.kind = Z3_V_BOOL; f->value.as.b = v; }
}

static void set_int(z3_resource *r, const char *key, int64_t v)
{
    z3_field *f = field_of(r, key);
    if (f) { f->value.kind = Z3_V_INT; f->value.as.i = v; }
}

static void set_real(z3_resource *r, const char *key, double v)
{
    z3_field *f = field_of(r, key);
    if (f) { f->value.kind = Z3_V_REAL; f->value.as.real = v; }
}

static void set_text(z3_resource *r, const char *key, const char *v)
{
    z3_field *f = field_of(r, key);
    if (f) { f->value.kind = Z3_V_STRING; z3_copy_string(f->value.as.text, sizeof f->value.as.text, v); }
}

static const char *text_of(z3_resource *r, const char *key)
{
    z3_field *f = field_of(r, key);
    return f && f->value.kind == Z3_V_STRING ? f->value.as.text : "";
}

static bool bool_of(z3_resource *r, const char *key)
{
    z3_field *f = field_of(r, key);
    return f && f->value.kind == Z3_V_BOOL && f->value.as.b;
}

static void onoff_text(z3_resource *r, bool on)
{
    set_bool(r, "power", on);
    set_text(r, "state_text", on ? "on" : "off");
}

static const char *media_titles[] = {"轻音乐精选", "古典茶时间", "雨声白噪音"};
static size_t media_index;

/* 动作语义：返回 Z3_OK 表示已应用，其它错误码原样上报。 */
static int apply(z3_resource *r, const char *a, const z3_value *v)
{
    if (!strcmp(a, "set_power") || !strcmp(a, "turn_on") || !strcmp(a, "turn_off")) {
        bool on = !strcmp(a, "turn_on") ? true : !strcmp(a, "turn_off") ? false : v->as.b;
        if (!strcmp(r->type, "climate")) {
            set_bool(r, "power", on);
            set_text(r, "state_text", on ? text_of(r, "hvac_mode") : "off");
            return Z3_OK;
        }
        onoff_text(r, on);
        return Z3_OK;
    }
    if (!strcmp(a, "set_brightness")) {
        set_int(r, "brightness", v->as.i);
        if (v->as.i > 0) onoff_text(r, true); /* 熄灯时拖亮度顺手点亮 */
        return Z3_OK;
    }
    if (!strcmp(a, "set_cover_position")) {
        set_int(r, "position", v->as.i);
        set_text(r, "state_text", v->as.i == 0 ? "closed" : "open");
        return Z3_OK;
    }
    if (!strcmp(a, "stop_cover")) return Z3_OK;
    if (!strcmp(a, "set_temperature")) {
        set_real(r, "target_temperature", v->as.real);
        return Z3_OK;
    }
    if (!strcmp(a, "set_hvac_mode")) {
        set_text(r, "hvac_mode", v->as.text);
        if (bool_of(r, "power")) set_text(r, "state_text", v->as.text);
        return Z3_OK;
    }
    if (!strcmp(a, "set_fan_percent")) {
        set_int(r, "fan_percent", v->as.i);
        onoff_text(r, v->as.i > 0);
        return Z3_OK;
    }
    if (!strcmp(a, "lock_action")) {
        if (v->as.i == 2) return Z3_UNSUPPORTED; /* mask=3：不支持 open */
        set_text(r, "state_text", v->as.i == 0 ? "locked" : "unlocked");
        return Z3_OK;
    }
    if (!strcmp(a, "play_pause")) {
        const char *s = text_of(r, "state_text");
        set_text(r, "state_text", !strcmp(s, "playing") ? "paused" : "playing");
        return Z3_OK;
    }
    if (!strcmp(a, "set_volume")) {
        set_int(r, "volume", v->as.i);
        return Z3_OK;
    }
    if (!strcmp(a, "next_track") || !strcmp(a, "previous_track")) {
        media_index = (media_index + (strcmp(a, "next_track") ? 2u : 1u)) % 3u;
        set_text(r, "media_title", media_titles[media_index]);
        set_text(r, "state_text", "playing");
        return Z3_OK;
    }
    return Z3_UNSUPPORTED;
}

/* ---------- 会话回调 ---------- */

static int configure(void *ctx, const char *json, size_t length)
{
    (void)ctx;
    yyjson_doc *doc = yyjson_read(json, length, 0);
    yyjson_val *enabled = doc ? yyjson_obj_get(yyjson_doc_get_root(doc), "enabled") : NULL;
    run_enabled = yyjson_is_bool(enabled) && yyjson_get_bool(enabled);
    if (doc) yyjson_doc_free(doc);
    /* 开关切换后全量实体转为脏，由 tick 发布新状态（含 offline->valid） */
    for (size_t i = 0; i < ent_count; ++i) ents[i].dirty = true;
    return Z3_OK;
}

static int start(void *ctx, const z3_host *h)
{
    (void)ctx;
    host = *h; /* 宿主表是临时的，必须整表拷贝 */
    int rc = build_entities();
    if (rc) return rc;
    /* configure 先于 start：关闭态的初始发布就是 unavailable，不留 VALID 一闪 */
    if (!run_enabled)
        for (size_t i = 0; i < ent_count; ++i) ents[i].r.quality = Z3_UNAVAILABLE;
    /* 初始资源必须在返回前发布完：宿主收到 READY 即认为启动完成 */
    for (size_t i = 0; i < ent_count; ++i)
        if (h->publish(h->context, h->identity, &ents[i].r)) return Z3_FAILED;
    return Z3_OK;
}

static int invoke(void *ctx, const z3_action_request *q)
{
    (void)ctx;
    for (size_t i = 0; i < ent_count; ++i) {
        z3_resource *r = &ents[i].r;
        if (strcmp(r->id, q->resource_id)) continue;
        if (r->quality != Z3_VALID) return Z3_OFFLINE;
        int rc = z3_resource_validate_argument(r, q->action, &q->argument);
        if (rc) return rc;
        rc = apply(r, q->action, &q->argument);
        if (rc) return rc;
        ents[i].dirty = true;
        for (size_t j = 0; j < task_count; ++j)
            if (tasks[j] == q->task_id) return Z3_OK;
        if (task_count >= TASK_MAX) return Z3_LIMIT;
        tasks[task_count++] = q->task_id;
        return Z3_OK;
    }
    return Z3_NOT_FOUND;
}

static double now_seconds(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

static double rnd(void) /* [0,1)，确定性 LCG，让漂移可复现 */
{
    lcg = lcg * 6364136223846793005ull + 1442695040888963407ull;
    return (double)(lcg >> 11) / 9007199254740992.0;
}

static void publish_dirty(void)
{
    for (size_t i = 0; i < ent_count; ++i) {
        if (!ents[i].dirty) continue;
        ents[i].dirty = false;
        if (host.publish(host.context, host.identity, &ents[i].r)) exit(3);
    }
}

static void tick(void *ctx)
{
    (void)ctx;
    if (!run_enabled) {
        /* 关闭态：把所有实体标记为 unavailable 发布一次（quality 变化即再发布） */
        bool changed = false;
        for (size_t i = 0; i < ent_count; ++i) {
            if (ents[i].r.quality != Z3_UNAVAILABLE) { ents[i].r.quality = Z3_UNAVAILABLE; ents[i].dirty = true; changed = true; }
        }
        if (changed) publish_dirty();
        return;
    }
    bool was_offline = false;
    for (size_t i = 0; i < ent_count; ++i)
        if (ents[i].r.quality != Z3_VALID) { ents[i].r.quality = Z3_VALID; ents[i].dirty = true; was_offline = true; }
    (void)was_offline;
    /* 先发布 invoke 应用的新状态，再上报任务终态：订阅方收到完成时已看到最终状态 */
    publish_dirty();
    for (size_t j = 0; j < task_count; ++j)
        if (host.complete(host.context, host.identity, tasks[j], Z3_TASK_SUCCEEDED, Z3_OK)) exit(5);
    task_count = 0;

    double t = now_seconds();
    for (size_t i = 0; i < ent_count; ++i) {
        ent *e = &ents[i];
        if (strcmp(e->r.type, "sensor")) continue;
        double v = e->base + e->amp * sin(TWO_PI * t / e->period + e->phase)
                 + (rnd() - 0.5) * e->amp * 0.04;
        if (v < e->lo) v = e->lo;
        if (v > e->hi) v = e->hi;
        z3_field *f = field_of(&e->r, "value");
        if (f && f->value.kind == Z3_V_REAL && fabs(f->value.as.real - v) < 0.049) continue;
        set_real(&e->r, "value", v);
        char text[32];
        snprintf(text, sizeof text, "%.1f", v);
        set_text(&e->r, "state_text", text);
        e->dirty = true;
    }
    /* 门窗人体按单调时间规律开合，展示状态变化链路 */
    struct { const char *suffix; bool on; const char *name; } pattern[] = {
        {"binary_sensor.motion", fmod(t, 60.0) < 12.0, "人体感应"},
        {"binary_sensor.door", fmod(t, 120.0) >= 100.0, "入户门"},
        {"binary_sensor.window", fmod(t, 600.0) >= 560.0, "客厅窗磁"},
    };
    for (size_t i = 0; i < sizeof pattern / sizeof pattern[0]; ++i) {
        char id[64];
        if (snprintf(id, sizeof id, "%s.%s", ID, pattern[i].suffix) >= (int)sizeof id) continue;
        for (size_t j = 0; j < ent_count; ++j) {
            ent *e = &ents[j];
            if (strcmp(e->r.id, id)) continue;
            const char *want = pattern[i].on ? "on" : "off";
            if (!strcmp(text_of(&e->r, "state_text"), want)) continue;
            set_text(&e->r, "state_text", want);
            e->dirty = true;
        }
    }
    publish_dirty();
}

int main(int argc, char **argv)
{
    if (argc != 2 || strcmp(argv[1], "--z3-session-v1")) return 2;
    const z3_plugin plugin = {
        .api_version = Z3_SDK_V2, .id = ID, .context = NULL,
        .start = start, .invoke = invoke,
    };
    return z3_worker_run_configured(&plugin, tick, 1000, schema, configure) ? 1 : 0;
}

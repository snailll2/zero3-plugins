#include <z3/ui_native_full.h>
#include <z3/lvgl_target_id.h>

#include <math.h>
#include <errno.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MD_SLOT_COUNT 1u
#define MD_SERIES_MAX 3u
#define MD_RESOURCE_SLOTS 3u
#define MD_HISTORY_MAX Z3N_GLOBAL_HISTORY_MAX
#define MD_TIMER_PERIOD_MS 1000u
#define MD_TEXT_CAP 64u
#define MD_LEGEND_CAP (2u * MD_TEXT_CAP + 32u + 4u)
#define MD_CHART_LINE 0u
#define MD_CHART_BAR 1u
#define MD_CHART_AREA 2u
#define MD_CHART_SCATTER 3u
#define MD_CHART_GAUGE 4u
#define MD_CHART_RING 5u
/* i18n keys live in the signed plugin.<package>.* namespace (Z3I18N01 catalog). */
#define MD_TR(key) ("plugin.monitoring-dashboard-ui." key)

/* Key + Chinese fallback pair. Module-level constant tables keep only these
 * records; the text is resolved through z3n_host.translate at render time. */
typedef struct { const char *key; const char *fallback; } md_text;

typedef struct monitoring_ui monitoring_ui;

typedef struct {
    monitoring_ui *owner;
    unsigned index;
    char field[MD_TEXT_CAP];
    char label[MD_TEXT_CAP];
    char unit[MD_TEXT_CAP];
    double current;
    double minimum;
    double maximum;
    double right_min, right_max;
    char right_unit[MD_TEXT_CAP];
    unsigned axes[MD_SERIES_MAX], source_slots[MD_SERIES_MAX];
    char series_labels[MD_SERIES_MAX][MD_TEXT_CAP];
    bool dual_enabled, left_valid, right_valid;
    uint32_t time_window_seconds;
    bool left_fixed, right_fixed, warning_set, critical_set, chart_options_invalid;
    double fixed_left_min, fixed_left_max, fixed_right_min, fixed_right_max;
    double warning_threshold, critical_threshold;
    bool current_valid;
    const md_text *quality_text;
    uint64_t first_ms, last_ms;
    uint32_t primary_count;
    double primary_min, primary_max, primary_mean;
    uint32_t chart_type;
    uint32_t sample_count;
    uint32_t valid_count;
    int history_status;
    char series_fields[MD_SERIES_MAX][MD_TEXT_CAP];
    z3n_global_sample samples[MD_SERIES_MAX][MD_HISTORY_MAX];
    uint32_t series_sample_count[MD_SERIES_MAX];
    uint32_t series_valid_count[MD_SERIES_MAX];
    uint32_t series_count;
    uint32_t series_rgb[MD_SERIES_MAX];
    uint32_t hidden_mask; /* detail-only, transient */
    bool cursor_active;
    uint64_t cursor_ms;
    char live_legend[MD_SERIES_MAX][MD_LEGEND_CAP];

    lv_obj_t *card_tile;
    lv_obj_t *card_title;
    lv_obj_t *card_value;
    lv_obj_t *card_unit;
    lv_obj_t *card_arc;
    lv_obj_t *card_plot;
    bool card_plot_fits;

    lv_obj_t *detail_tile;
    lv_obj_t *detail_title;
    lv_obj_t *detail_value;
    lv_obj_t *detail_unit;
    lv_obj_t *detail_chart;
    lv_chart_series_t *detail_series[MD_SERIES_MAX];
    lv_obj_t *detail_custom_plot;
    lv_obj_t *detail_arc;
    lv_obj_t *detail_history_hint;
    lv_obj_t *detail_legend[MD_SERIES_MAX];
    lv_obj_t *card_status, *detail_status, *detail_stats, *detail_range;
    lv_obj_t *card_legend[MD_SERIES_MAX];
    int32_t detail_height;
    bool overlay_invalid;
    bool detail_stats_fit;
    int32_t detail_width, card_width, card_height;
    int32_t card_x, card_y, detail_x, detail_y;
} metric_view;

struct monitoring_ui {
    const z3n_full_host *full_host;
    const z3n_host *host_v3;
    const z3n_host *host_v2;
    const z3n_host *host;
    lv_obj_t *card_root;
    lv_obj_t *detail_root;
    lv_obj_t *card_header;
    lv_obj_t *detail_header;
    metric_view metric[MD_SLOT_COUNT];
    char title[MD_TEXT_CAP];
    uint32_t refresh_ms;
    uint32_t history_points;
    uint32_t elapsed_ms;
    uint32_t background;
    uint32_t card_color;
    uint32_t text_color;
    uint32_t accent_color;
    uint32_t chart_color;
    bool chart_color_set;
    uint32_t disabled_color;
    uint64_t config_revision;
    bool config_revision_known;
    bool history_initialized;
    bool enabled;
    lv_obj_t *disabled_label;
    lv_obj_t *card_disabled_label;
    lv_obj_t *card_status, *detail_status;
    bool card_status_fit, detail_status_fit;
    uint32_t configured_points, view_points;
    bool refresh_requested;
    /* Detail-only chart/label writes were skipped while the host keeps the
     * detail tree hidden; a catch-up refresh runs once it is shown again. */
    bool detail_dirty;
};

static const uint32_t series_colors[MD_SERIES_MAX] = {0x4D9EFFu,0x29B88Au,0xE9A84Au};

static uint32_t metric_rgb(const metric_view *m)
{
    return m->owner->chart_color_set ? m->owner->chart_color : m->owner->accent_color;
}
static lv_color_t series_color(const metric_view *m,uint32_t index)
{
    return lv_color_hex(index ? m->series_rgb[index] : metric_rgb(m));
}
static const char *const default_fields[MD_SLOT_COUNT] = {"value"};
static const md_text default_labels[MD_SLOT_COUNT] = {{MD_TR("label.default"),"指标"}};
static const char *const field_config_keys[MD_SLOT_COUNT] = {"field"};
static const char *const chart_config_keys[MD_SLOT_COUNT] = {"chart"};

static const md_text quality_bad_overlay={MD_TR("state.bad_overlay"),"叠加无效"};
static const md_text quality_bad_field={MD_TR("state.bad_field"),"字段无效"};
static const md_text quality_live={MD_TR("state.live"),"实时"};
static const md_text quality_unbound={MD_TR("state.unbound"),"未绑定"};
static const md_text quality_stale={MD_TR("state.stale"),"数据过期"};
static const md_text quality_no_field={MD_TR("state.no_field"),"无对应字段"};
static const md_text quality_no_data={MD_TR("state.no_data"),"无数据"};
static const md_text quality_offline={MD_TR("state.offline"),"离线"};

static void set_hidden(lv_obj_t *object, bool hidden)
{
    if (!object) return;
    lv_obj_set_hidden(object, hidden);
}

/* z3n_host ABI 7 translate(): plugin.<package>.* lookup. The result is a
 * borrowed pointer valid only until the next translate() call on this thread;
 * call it at the moment the label text is set and never cache the pointer. */
static const char *tr(const z3n_host *host,const char *key,const char *fallback)
{
    return host&&host->translate?host->translate(host->context,key,fallback):fallback;
}

/* Title that equals the signed schema default ("Metric") or the i18n fallback
 * ("指标") counts as "not customized"; the bound resource name is shown then. */
static bool title_is_default(const char *title)
{
    return !strcmp(title,"Metric")||!strcmp(title,default_labels[0].fallback);
}

static void copy_text(char *dst, size_t cap, const char *src, const char *fallback)
{
    const char *value = src && *src ? src : fallback;
    if (!value) value = "";
    size_t length = strnlen(value, cap - 1);
    memcpy(dst, value, length);
    dst[length] = '\0';
}

static int read_config(monitoring_ui *ui, const char *key, z3n_value *value)
{
    if (!ui || !ui->host_v3 || !ui->host_v3->config_value || !key || !value)
        return Z3N_INVALID;
    memset(value, 0, sizeof(*value));
    return ui->host_v3->config_value(ui->host->context, key, value);
}

static void read_text_config(monitoring_ui *ui, const char *key,
                             char *dst, size_t cap, const char *fallback)
{
    z3n_value value;
    if (read_config(ui, key, &value) == Z3N_OK && value.kind == Z3N_STRING &&
        memchr(value.as.text, '\0', sizeof(value.as.text))) {
        copy_text(dst, cap, value.as.text, fallback);
    } else {
        copy_text(dst, cap, NULL, fallback);
    }
}

static uint32_t read_uint_config(monitoring_ui *ui, const char *key,
                                 uint32_t fallback, uint32_t minimum, uint32_t maximum)
{
    z3n_value value;
    if (read_config(ui, key, &value) != Z3N_OK || value.kind != Z3N_INT ||
        value.as.integer < (int64_t)minimum || value.as.integer > (int64_t)maximum)
        return fallback;
    return (uint32_t)value.as.integer;
}
static bool config_number(const char *text, double *out)
{
    if (!text || !*text || !out) return false;
    for (const unsigned char *p=(const unsigned char *)text; *p; ++p)
        if (isspace(*p)) return false;
    errno=0; char *end=NULL; double value=strtod(text,&end);
    if (errno==ERANGE || end==text || !end || *end || !isfinite(value)) return false;
    *out=value; return true;
}
static bool read_axis_range(monitoring_ui *ui,const char *min_key,const char *max_key,
                            bool *fixed,double *minimum,double *maximum)
{
    char lo[32],hi[32]; double a=0,b=0;
    read_text_config(ui,min_key,lo,sizeof(lo),"auto");
    read_text_config(ui,max_key,hi,sizeof(hi),"auto");
    bool auto_lo=!strcmp(lo,"auto"),auto_hi=!strcmp(hi,"auto");
    if(auto_lo&&auto_hi){*fixed=false;return true;}
    if(auto_lo||auto_hi||!config_number(lo,&a)||!config_number(hi,&b)||!(a<b))return false;
    *fixed=true;*minimum=a;*maximum=b;return true;
}
static bool read_threshold(monitoring_ui *ui,const char *key,bool *enabled,double *value)
{
    char text[32];read_text_config(ui,key,text,sizeof(text),"off");
    if(!strcmp(text,"off")){*enabled=false;return true;}
    if(!config_number(text,value))return false;
    *enabled=true;return true;
}
static void read_metric_chart_options(monitoring_ui *ui,metric_view *metric)
{
    metric->chart_options_invalid=false;
    uint32_t window=read_uint_config(ui,"time_window",0,0,86400);
    if(window!=0&&window!=300&&window!=900&&window!=3600&&window!=21600&&window!=86400){
        metric->chart_options_invalid=true;window=0;
    }
    metric->time_window_seconds=window;
    metric->left_fixed=metric->right_fixed=false;
    metric->warning_set=metric->critical_set=false;
    if(!read_axis_range(ui,"left_min","left_max",&metric->left_fixed,&metric->fixed_left_min,&metric->fixed_left_max))metric->chart_options_invalid=true;
    if(!read_axis_range(ui,"right_min","right_max",&metric->right_fixed,&metric->fixed_right_min,&metric->fixed_right_max))metric->chart_options_invalid=true;
    if(!read_threshold(ui,"threshold_warning",&metric->warning_set,&metric->warning_threshold))metric->chart_options_invalid=true;
    if(!read_threshold(ui,"threshold_critical",&metric->critical_set,&metric->critical_threshold))metric->chart_options_invalid=true;
    if(metric->warning_set&&metric->critical_set&&metric->warning_threshold>=metric->critical_threshold)metric->chart_options_invalid=true;
    if(metric->chart_options_invalid){
        metric->left_fixed=metric->right_fixed=false;
        metric->warning_set=metric->critical_set=false;
        metric->time_window_seconds=0;
    }
}

static bool read_rgb(monitoring_ui *ui,const char *key,uint32_t *out)
{
    z3n_value v;
    if(read_config(ui,key,&v)!=Z3N_OK || v.kind!=Z3N_STRING ||
       !memchr(v.as.text,0,sizeof(v.as.text)) || strlen(v.as.text)!=7 || v.as.text[0]!='#')return false;
    uint32_t rgb=0;
    for(unsigned i=1;i<7;i++){
        unsigned char ch=(unsigned char)v.as.text[i];
        unsigned n=ch>='0'&&ch<='9'?ch-'0':ch>='a'&&ch<='f'?ch-'a'+10:ch>='A'&&ch<='F'?ch-'A'+10:16;
        if(n>15)return false;
        rgb=(rgb<<4)|n;
    }
    *out=rgb;return true;
}
static void read_chart_color(monitoring_ui *ui)
{
    ui->chart_color_set=read_rgb(ui,"color",&ui->chart_color);
}

static bool numeric_value(const z3n_value *value, double *out)
{
    if (!value || !out) return false;
    if (value->kind == Z3N_INT) *out = (double)value->as.integer;
    else if (value->kind == Z3N_REAL) *out = value->as.real;
    else return false;
    return isfinite(*out);
}

static int32_t chart_value(double value)
{
    double scaled = value * 10.0;
    if (scaled > 1000000000.0) return 1000000000;
    if (scaled < -1000000000.0) return -1000000000;
    return (int32_t)(scaled >= 0.0 ? scaled + 0.5 : scaled - 0.5);
}

static void format_number(double value, char *out, size_t cap)
{
    double nearest = round(value);
    if (fabs(value - nearest) < 0.05 && fabs(value) < 1000000000.0)
        (void)snprintf(out, cap, "%.0f", value);
    else if(fabs(value)>=1000000000.0) (void)snprintf(out,cap,"%.3g",value);
    else
        (void)snprintf(out, cap, "%.1f", value);
}

static int read_string_field(monitoring_ui *ui, unsigned slot,
                             const char *field, char *out, size_t cap)
{
    z3n_value value;
    if (!ui || !ui->host_v2 || !ui->host_v2->field_at || !field || !out || !cap)
        return Z3N_INVALID;
    memset(&value, 0, sizeof(value));
    int rc = ui->host_v2->field_at(ui->host->context, slot, field, &value);
    if (rc != Z3N_OK || value.kind != Z3N_STRING ||
        !memchr(value.as.text, '\0', sizeof(value.as.text))) return Z3N_NOT_FOUND;
    copy_text(out, cap, value.as.text, "");
    return Z3N_OK;
}

static void infer_unit(const char *field, char *out, size_t cap)
{
    if (!out || cap == 0) return;
    const char *unit = "";
    if (field) {
        size_t n = strlen(field);
        if (n >= 8 && strcmp(field + n - 8, "_percent") == 0) unit = "%";
        else if ((n >= 13 && strcmp(field + n - 13, "_temperature_c") == 0) ||
                 (n >= 2 && strcmp(field + n - 2, "_c") == 0)) unit = "°C";
        else if (n >= 4 && strcmp(field + n - 4, "_mhz") == 0) unit = "MHz";
        else if (n >= 4 && strcmp(field + n - 4, "_ghz") == 0) unit = "GHz";
        else if (n >= 5 && strcmp(field + n - 5, "_mbps") == 0) unit = "Mbps";
        else if (n >= 2 && strcmp(field + n - 2, "_w") == 0) unit = "W";
        else if (n >= 4 && strcmp(field + n - 4, "_rpm") == 0) unit = "RPM";
        else if (n >= 3 && strcmp(field + n - 3, "_ms") == 0) unit = "ms";
        else if (n >= 6 && strcmp(field + n - 6, "_bytes") == 0) unit = "B";
    }
    (void)snprintf(out, cap, "%s", unit);
}

static double gauge_maximum(const metric_view *metric)
{
    if (strstr(metric->field, "percent") || strcmp(metric->unit, "%") == 0)
        return 100.0;
    double maximum = metric->maximum;
    if (metric->current_valid && metric->current > maximum) maximum = metric->current;
    if (maximum <= 0.0) maximum = 100.0;
    maximum *= 1.15;
    if (maximum < 1.0) maximum = 1.0;
    if (maximum > 1000000000.0) maximum = 1000000000.0;
    return maximum;
}

static void update_arc(lv_obj_t *arc, const metric_view *metric, bool ring)
{
    if (!arc) return;
    double maximum = gauge_maximum(metric);
    int32_t range_max = maximum > 1000000000.0 ? 1000000000 : (int32_t)(maximum + 0.5);
    if (range_max < 1) range_max = 1;
    int32_t value = !metric->current_valid || metric->current <= 0.0 ? 0 :
        metric->current >= 1000000000.0 ? 1000000000 : (int32_t)(metric->current + 0.5);
    if (value < 0) value = 0;
    if (value > range_max) value = range_max;
    lv_arc_set_range(arc, 0, range_max);
    lv_arc_set_bg_angles(arc, ring ? 0 : 135, ring ? 360 : 315);
    lv_arc_set_value(arc, value);
}

/* The ZERO3 native host exports the editor's CJK font slots as dynamic symbols.
 * Weak references keep host render tests and non-ZERO3 hosts working: when the
 * slots are absent or not initialized, fall back to the Montserrat fonts. */
extern lv_font_t *z3_px12 __attribute__((weak));
extern lv_font_t *z3_px14 __attribute__((weak));
extern lv_font_t *z3_px16 __attribute__((weak));
extern lv_font_t *z3_px20 __attribute__((weak));
extern lv_font_t *z3_px24 __attribute__((weak));
extern lv_font_t *z3_px28 __attribute__((weak));
extern lv_font_t *z3_px34 __attribute__((weak));
static lv_font_t *host_font_slot(lv_font_t **slot)
{
    return slot ? *slot : NULL;
}
static const lv_font_t *cjk_font(unsigned size)
{
    lv_font_t *font = NULL;
    if (size >= 34) font = host_font_slot(&z3_px34);
    else if (size >= 28) font = host_font_slot(&z3_px28);
    else if (size >= 24) font = host_font_slot(&z3_px24);
    else if (size >= 20) font = host_font_slot(&z3_px20);
    else if (size >= 16) font = host_font_slot(&z3_px16);
    else if (size >= 13) font = host_font_slot(&z3_px14);
    else font = host_font_slot(&z3_px12);
    return font;
}

static const lv_font_t *font_for(unsigned size)
{
    const lv_font_t *cjk = cjk_font(size);
    if (cjk) return cjk;
#if LV_FONT_MONTSERRAT_36
    if (size >= 36) return &lv_font_montserrat_36;
#endif
#if LV_FONT_MONTSERRAT_28
    if (size >= 28) return &lv_font_montserrat_28;
#endif
#if LV_FONT_MONTSERRAT_20
    if (size >= 20) return &lv_font_montserrat_20;
#endif
#if LV_FONT_MONTSERRAT_16
    if (size >= 16) return &lv_font_montserrat_16;
#endif
#if LV_FONT_MONTSERRAT_12
    if (size <= 12) return &lv_font_montserrat_12;
#endif
    (void)size;
    return LV_FONT_DEFAULT;
}

static void label_geometry(lv_obj_t *obj, int32_t x, int32_t y,
                           int32_t w, int32_t h, unsigned font)
{
    lv_obj_set_pos(obj,x,y);
    lv_obj_set_size(obj,w > 0 ? w : 1,h > 0 ? h : 1);
    lv_obj_set_style_text_font(obj,font_for(font),0);
    lv_label_set_long_mode(obj,LV_LABEL_LONG_DOT);
}

static const char *short_field(const z3n_host *host,const char *key);
static bool shown_in_detail(const metric_view *m,unsigned i)
{
    return !(m->hidden_mask & (1u<<i));
}
static bool sample_valid(const z3n_global_sample *s)
{
    return s->valid && s->quality==Z3N_VALID && !s->new_session && isfinite(s->value);
}
/* Nearest actual record (including invalid markers), bounded to half a nominal
 * sample bin. Do not substitute a distant value across missing data. */
static const z3n_global_sample *cursor_sample(const metric_view *m,unsigned series,uint64_t tolerance)
{
    const z3n_global_sample *best=NULL;uint64_t distance=UINT64_MAX;
    for(uint32_t i=0;i<m->series_sample_count[series];i++){
        const z3n_global_sample *s=&m->samples[series][i];
        uint64_t d=s->time_ms>m->cursor_ms?s->time_ms-m->cursor_ms:m->cursor_ms-s->time_ms;
        if(d<=distance){best=s;distance=d;}
    }
    return best&&distance<=tolerance&&sample_valid(best)?best:NULL;
}
static uint64_t cursor_tolerance(const metric_view *m)
{
    uint32_t points=m->owner->history_points;
    return (m->last_ms-m->first_ms)/(2u*(points>1?points-1:1));
}
static double axis_ratio(const metric_view *m,unsigned series,double value)
{
    double lo=m->axes[series]?m->right_min:m->minimum;
    double hi=m->axes[series]?m->right_max:m->maximum;
    double scale=fmax(1.0,fmax(fabs(lo),fabs(hi)));
    double span=hi/scale-lo/scale;
    double ratio=span>0?(value/scale-lo/scale)/span:0.5;
    return fmax(0.0,fmin(1.0,ratio));
}
static int axis_margin(const metric_view *m,const lv_area_t *a)
{
    return m->right_unit[0] && a->x2-a->x1>=200 ? 44 : 4;
}
static void update_range_label(metric_view *metric)
{
    const z3n_host *host=metric->owner->host;
    char info[192],lo[24],hi[24];
    if(metric->cursor_active && metric->valid_count && metric->cursor_ms>=metric->first_ms && metric->cursor_ms<=metric->last_ms){
        snprintf(info,sizeof(info),tr(host,MD_TR("range.cursor"),"游标 +%.1fs | ~ 最近 <=%llums | 点按游标清除"),
          (double)(metric->cursor_ms-metric->first_ms)/1000.0,(unsigned long long)cursor_tolerance(metric));
    }else if(metric->chart_type==MD_CHART_GAUGE||metric->chart_type==MD_CHART_RING){
        format_number(gauge_maximum(metric),hi,sizeof(hi));
        snprintf(info,sizeof(info),tr(host,MD_TR("range.gauge"),"仪表 0 - %s%s%s"),hi,metric->unit[0]?" ":"",metric->unit);
    }else if(!metric->valid_count) snprintf(info,sizeof(info),"%s",tr(host,MD_TR("range.history_unavailable"),"历史不可用"));
    else if(metric->right_unit[0]){
        char rl[24],rh[24];format_number(metric->minimum,lo,sizeof(lo));format_number(metric->maximum,hi,sizeof(hi));
        format_number(metric->right_min,rl,sizeof(rl));format_number(metric->right_max,rh,sizeof(rh));
        snprintf(info,sizeof(info),"L %.16s-%.16s %.8s | R %.16s-%.16s %.8s",metric->left_valid?lo:"--",metric->left_valid?hi:"--",metric->unit,metric->right_valid?rl:"--",metric->right_valid?rh:"--",metric->right_unit);
    }else{
        format_number(metric->minimum,lo,sizeof(lo));format_number(metric->maximum,hi,sizeof(hi));
        unsigned long long secs=(unsigned long long)((metric->last_ms>=metric->first_ms?metric->last_ms-metric->first_ms:0)/1000);
        /* Two live translate() results are not allowed; copy the marker first. */
        char binned[24];
        copy_text(binned,sizeof(binned),metric->chart_type==MD_CHART_BAR?tr(host,MD_TR("range.binned")," | 分箱"):"",NULL);
        snprintf(info,sizeof(info),tr(host,MD_TR("range.scale"),"%llus | 坐标 %s - %s%s"),secs,lo,hi,binned);
    }
    if(metric->time_window_seconds){
        const char *window=metric->time_window_seconds==300?"5m":metric->time_window_seconds==900?"15m":metric->time_window_seconds==3600?"1h":metric->time_window_seconds==21600?"6h":"24h";
        size_t used=strlen(info);snprintf(info+used,sizeof(info)-used,tr(host,MD_TR("range.window")," | 窗口 %s"),window);
    }
    if(metric->warning_set||metric->critical_set){
        size_t used=strlen(info);char warn[24],crit[24];
        if(metric->warning_set)format_number(metric->warning_threshold,warn,sizeof(warn));else copy_text(warn,sizeof(warn),"off",NULL);
        if(metric->critical_set)format_number(metric->critical_threshold,crit,sizeof(crit));else copy_text(crit,sizeof(crit),"off",NULL);
        snprintf(info+used,sizeof(info)-used,tr(host,MD_TR("range.thresholds")," | 警告 %s 严重 %s"),warn,crit);
    }
    if(metric->chart_options_invalid){size_t used=strlen(info);snprintf(info+used,sizeof(info)-used,"%s",tr(host,MD_TR("range.invalid_options")," | 选项无效，已回退自动"));}
    lv_label_set_text(metric->detail_range,info);
}

static void update_detail_selection(metric_view *m)
{
    if(!m->valid_count||m->cursor_ms<m->first_ms||m->cursor_ms>m->last_ms||m->series_count<2||m->chart_type>=MD_CHART_GAUGE)m->cursor_active=false;
    for(unsigned j=0;j<m->series_count;j++){
        char label[128],num[32];
        if(!shown_in_detail(m,j))snprintf(label,sizeof(label),tr(m->owner->host,MD_TR("series.hidden"),"%s（隐藏）"),m->series_labels[j]);
        else if(m->cursor_active){
            const z3n_global_sample *sample=cursor_sample(m,j,cursor_tolerance(m));
            if(sample)format_number(sample->value,num,sizeof(num));else copy_text(num,sizeof(num),"--",NULL);
            snprintf(label,sizeof(label),"%s%s %s%s%s%.8s",m->right_unit[0]?(m->axes[j]?"R ":"L "):"",m->series_labels[j],sample&&sample->time_ms!=m->cursor_ms?"~":"",num,m->right_unit[0]?" ":"",m->right_unit[0]?(m->axes[j]?m->right_unit:m->unit):"");
        }else copy_text(label,sizeof(label),m->live_legend[j],"");
        lv_label_set_text(m->detail_legend[j],label);
        lv_obj_set_style_text_color(m->detail_legend[j],shown_in_detail(m,j)?series_color(m,j):lv_color_hex(m->owner->disabled_color),0);
    }
    update_range_label(m);
    lv_obj_invalidate(m->detail_custom_plot);
}
static void legend_click(lv_event_t *event)
{
    metric_view *m=lv_event_get_user_data(event);
    if(!m||!m->owner->enabled||m->series_count<2||m->chart_type>=MD_CHART_GAUGE)return;
    for(unsigned i=0;i<m->series_count;i++)if(lv_event_get_target(event)==m->detail_legend[i]){
        uint32_t next=m->hidden_mask^(1u<<i);
        if(next==((1u<<m->series_count)-1u))return; /* keep at least one */
        m->hidden_mask=next;update_detail_selection(m);return;
    }
}
static void plot_click(lv_event_t *event)
{
    metric_view *m=lv_event_get_user_data(event);lv_indev_t *indev=lv_indev_active();
    if(!m||!m->owner->enabled||!indev||lv_indev_get_type(indev)!=LV_INDEV_TYPE_POINTER||m->series_count<2||!m->valid_count||!m->detail_stats_fit)return;
    lv_area_t bounds;lv_point_t point;lv_obj_get_coords(m->detail_custom_plot,&bounds);lv_indev_get_point(indev,&point);
    int margin=axis_margin(m,&bounds);
    int32_t width=bounds.x2-bounds.x1-2*margin;
    if(width<4)return;
    int32_t dx=point.x-bounds.x1-margin;if(dx<0)dx=0;if(dx>width)dx=width;
    uint64_t span=m->last_ms-m->first_ms;
    /* quotient/remainder avoids integer overflow even with long spans */
    uint64_t target=m->first_ms+(span/(uint64_t)width)*(uint64_t)dx+(span%(uint64_t)width)*(uint64_t)dx/(uint64_t)width;
    if(m->cursor_active){uint64_t d=target>m->cursor_ms?target-m->cursor_ms:m->cursor_ms-target;if(d<=span/20u){m->cursor_active=false;update_detail_selection(m);return;}}
    m->cursor_ms=target;m->cursor_active=true;update_detail_selection(m);
}
static void update_value_labels(metric_view *metric)
{
    char text[48];
    if (metric->current_valid) {
        format_number(metric->current, text, sizeof(text));
        lv_label_set_text(metric->card_value, text);
        lv_label_set_text(metric->detail_value, text);
        lv_label_set_text(metric->card_unit, metric->unit);
        lv_label_set_text(metric->detail_unit, metric->unit);
    } else {
        lv_label_set_text(metric->card_value, "--");
        lv_label_set_text(metric->detail_value, "--");
        lv_label_set_text(metric->card_unit, "");
        lv_label_set_text(metric->detail_unit, "");
    }
    lv_label_set_text(metric->card_title, metric->label);
    lv_label_set_text(metric->detail_title, metric->label);
    const char *status=metric->quality_text
        ?tr(metric->owner->host,metric->quality_text->key,metric->quality_text->fallback)
        :tr(metric->owner->host,MD_TR("state.waiting"),"等待中");
    lv_label_set_text(metric->card_status,status);
    lv_label_set_text(metric->detail_status,status);
    update_range_label(metric);
    lv_color_t status_color=lv_color_hex(metric->current_valid ? metric->owner->text_color : metric->owner->disabled_color);
    lv_obj_set_style_text_color(metric->card_status,status_color,0);
    lv_obj_set_style_text_color(metric->detail_status,status_color,0);
    uint32_t value_rgb=metric->owner->chart_color_set?metric->owner->chart_color:metric->owner->accent_color;
    if(metric->current_valid&&metric->critical_set&&metric->current>=metric->critical_threshold)value_rgb=0xF87171u;
    else if(metric->current_valid&&metric->warning_set&&metric->current>=metric->warning_threshold)value_rgb=0xE9A84Au;
    else if(!metric->current_valid)value_rgb=metric->owner->disabled_color;
    lv_obj_set_style_text_color(metric->card_value,lv_color_hex(value_rgb),0);
    lv_obj_set_style_text_color(metric->detail_value,lv_color_hex(value_rgb),0);
    update_arc(metric->card_arc, metric, metric->chart_type != MD_CHART_GAUGE);
    update_arc(metric->detail_arc, metric, metric->chart_type == MD_CHART_RING);
    if((metric->chart_type==MD_CHART_GAUGE||metric->chart_type==MD_CHART_RING) && !metric->current_valid)
        lv_label_set_text(metric->detail_history_hint,tr(metric->owner->host,MD_TR("state.no_current"),"当前数值不可用"));
}

static void update_chart_visibility(metric_view *metric)
{
    bool threshold_plot=metric->warning_set||metric->critical_set;
    bool native_chart = metric->chart_type == MD_CHART_LINE && metric->series_count <= 1 && !threshold_plot;
    bool custom_plot = (metric->chart_type == MD_CHART_LINE && (metric->series_count > 1 || threshold_plot)) || metric->chart_type == MD_CHART_AREA || metric->chart_type == MD_CHART_SCATTER || metric->chart_type == MD_CHART_BAR;
    bool arc_plot = metric->chart_type == MD_CHART_GAUGE || metric->chart_type == MD_CHART_RING;
    set_hidden(metric->card_plot, !metric->card_plot_fits || arc_plot || !metric->valid_count || (metric->right_unit[0]&&metric->card_width<222));
    set_hidden(metric->card_arc, !metric->card_plot_fits || !arc_plot || !metric->current_valid);
    if (native_chart || metric->chart_type==MD_CHART_BAR) lv_chart_set_type(metric->detail_chart, metric->chart_type == MD_CHART_BAR ? LV_CHART_TYPE_BAR : LV_CHART_TYPE_LINE);
    set_hidden(metric->detail_chart, !native_chart);
    set_hidden(metric->detail_custom_plot, !custom_plot);
    set_hidden(metric->detail_arc, !arc_plot || !metric->current_valid);
    if(arc_plot&&!metric->current_valid)lv_label_set_text(metric->detail_history_hint,tr(metric->owner->host,MD_TR("state.no_current"),"当前数值不可用"));
    else if(!metric->series_count)lv_label_set_text(metric->detail_history_hint,metric->overlay_invalid?tr(metric->owner->host,MD_TR("state.invalid_overlay"),"叠加配置无效：字段与资源必须不同，最多两种单位"):tr(metric->owner->host,MD_TR("state.choose_field"),"请选择数值字段"));
    else if(!metric->valid_count)lv_label_set_text(metric->detail_history_hint,
        metric->history_status==Z3N_UNSUPPORTED?tr(metric->owner->host,MD_TR("state.recorder_disabled"),"历史记录未启用"):
        metric->history_status==Z3N_NOT_FOUND?tr(metric->owner->host,MD_TR("state.field_not_recorded"),"字段未记录"):tr(metric->owner->host,MD_TR("state.no_history"),"无历史样本"));
    set_hidden(metric->detail_history_hint, arc_plot ? metric->current_valid : metric->valid_count != 0);
}

static void apply_metric_theme(metric_view *metric, const monitoring_ui *ui)
{
    lv_color_t accent = lv_color_hex(metric_rgb(metric));
    lv_obj_set_style_bg_color(metric->card_tile, lv_color_hex(ui->card_color), LV_PART_MAIN);
    lv_obj_set_style_bg_color(metric->detail_tile, lv_color_hex(ui->card_color), LV_PART_MAIN);
    lv_color_t border = lv_color_mix(lv_color_hex(ui->text_color),lv_color_hex(ui->card_color),24);
    lv_obj_set_style_border_color(metric->card_tile, border, LV_PART_MAIN);
    lv_obj_set_style_border_color(metric->detail_tile, border, LV_PART_MAIN);
    lv_obj_set_style_pad_all(metric->card_tile,0,0);
    lv_obj_set_style_pad_all(metric->detail_tile,0,0);
    lv_obj_set_style_border_width(metric->card_tile, 1, LV_PART_MAIN);
    lv_obj_set_style_border_width(metric->detail_tile, 1, LV_PART_MAIN);
    lv_obj_set_style_radius(metric->card_tile, 10, LV_PART_MAIN);
    lv_obj_set_style_radius(metric->detail_tile, 10, LV_PART_MAIN);
    lv_obj_set_style_text_color(metric->card_title, lv_color_hex(ui->text_color), LV_PART_MAIN);
    lv_obj_set_style_text_color(metric->detail_title, lv_color_hex(ui->text_color), LV_PART_MAIN);
    lv_obj_set_style_text_color(metric->card_value, accent, LV_PART_MAIN);
    lv_obj_set_style_text_color(metric->detail_value, accent, LV_PART_MAIN);
    lv_obj_set_style_text_color(metric->card_unit, lv_color_hex(ui->disabled_color), LV_PART_MAIN);
    lv_obj_set_style_text_color(metric->detail_unit, lv_color_hex(ui->disabled_color), LV_PART_MAIN);
    lv_obj_set_style_bg_color(metric->detail_chart, lv_color_hex(ui->background), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(metric->detail_chart, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(metric->detail_chart, 0, LV_PART_MAIN);
    lv_obj_set_style_line_color(metric->detail_chart, accent, LV_PART_ITEMS);
    lv_obj_set_style_line_width(metric->detail_chart, 2, LV_PART_ITEMS);
    lv_obj_set_style_line_color(metric->detail_chart, border, LV_PART_MAIN);
    lv_obj_set_style_line_opa(metric->detail_chart,LV_OPA_70,LV_PART_MAIN);
    lv_obj_set_style_pad_all(metric->detail_chart,4,LV_PART_MAIN);
    lv_obj_set_style_size(metric->detail_chart,0,0,LV_PART_INDICATOR);
    lv_obj_set_style_line_opa(metric->detail_chart, LV_OPA_COVER, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(metric->detail_chart, accent, LV_PART_ITEMS);
    lv_obj_set_style_bg_opa(metric->detail_chart, LV_OPA_60, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(metric->card_plot, lv_color_hex(ui->background), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(metric->card_plot, LV_OPA_40, LV_PART_MAIN);
    lv_obj_set_style_radius(metric->card_plot, 4, LV_PART_MAIN);
    lv_obj_set_style_bg_color(metric->detail_custom_plot, lv_color_hex(ui->background), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(metric->detail_custom_plot, LV_OPA_40, LV_PART_MAIN);
    lv_obj_set_style_radius(metric->detail_custom_plot, 6, LV_PART_MAIN);
    lv_obj_set_style_arc_color(metric->card_arc, border, LV_PART_MAIN);
    lv_obj_set_style_arc_color(metric->card_arc, accent, LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(metric->card_arc, 5, LV_PART_MAIN);
    lv_obj_set_style_arc_width(metric->card_arc, 5, LV_PART_INDICATOR);
    lv_obj_set_style_arc_opa(metric->card_arc, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_arc_opa(metric->card_arc, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(metric->detail_arc, border, LV_PART_MAIN);
    lv_obj_set_style_arc_color(metric->detail_arc, accent, LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(metric->detail_arc, 12, LV_PART_MAIN);
    lv_obj_set_style_arc_width(metric->detail_arc, 12, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(metric->card_arc, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_set_style_bg_opa(metric->detail_arc, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_set_style_text_color(metric->detail_history_hint, lv_color_hex(ui->disabled_color), LV_PART_MAIN);
    lv_obj_set_style_text_color(metric->detail_stats,lv_color_hex(ui->text_color),0);
    lv_obj_set_style_text_color(metric->detail_range,lv_color_hex(ui->disabled_color),0);
    lv_color_t status=lv_color_hex(metric->current_valid?ui->text_color:ui->disabled_color);
    lv_obj_set_style_text_color(metric->card_status,status,0);
    lv_obj_set_style_text_color(metric->detail_status,status,0);
    lv_obj_set_style_border_width(metric->card_plot,0,0);
    lv_obj_set_style_border_width(metric->detail_custom_plot,0,0);
    for(uint32_t series=0;series<MD_SERIES_MAX;++series){
        lv_obj_set_style_text_color(metric->detail_legend[series],series_color(metric,series),0);
        lv_obj_set_style_text_color(metric->card_legend[series],series_color(metric,series),0);
        lv_chart_set_series_color(metric->detail_chart,metric->detail_series[series],series_color(metric,series));
    }
}

static bool sample_point(const metric_view *metric, uint32_t series_index, uint32_t index,
                         const lv_area_t *bounds, int32_t width, int32_t height,
                         int32_t *x, int32_t *y)
{
    if (!metric || series_index >= metric->series_count || !bounds || !x || !y ||
        index >= metric->series_sample_count[series_index] ||
        metric->series_sample_count[series_index] == 0) return false;
    const z3n_global_sample *sample = &metric->samples[series_index][index];
    if (!sample->valid || sample->quality != Z3N_VALID || sample->new_session ||
        !isfinite(sample->value)) return false;
    double ratio = axis_ratio(metric,series_index,sample->value);
    double time_ratio = metric->last_ms > metric->first_ms ?
        (double)(sample->time_ms-metric->first_ms)/(double)(metric->last_ms-metric->first_ms) : 0.5;
    *x = bounds->x1 + 4 + (int32_t)(time_ratio * width);
    *y = bounds->y2 - 4 - (int32_t)(ratio * (double)height);
    return true;
}

static void draw_area_segment(lv_layer_t *layer, int32_t x0, int32_t y0,
                              int32_t x1, int32_t y1, int32_t baseline,
                              lv_color_t color)
{
    lv_draw_triangle_dsc_t triangle;
    lv_draw_triangle_dsc_init(&triangle);
    triangle.color = color;
    triangle.opa = LV_OPA_30;
    triangle.p[0].x = x0;
    triangle.p[0].y = y0;
    triangle.p[1].x = x1;
    triangle.p[1].y = y1;
    triangle.p[2].x = x1;
    triangle.p[2].y = baseline;
    lv_draw_triangle(layer, &triangle);

    triangle.p[0].x = x0;
    triangle.p[0].y = y0;
    triangle.p[1].x = x1;
    triangle.p[1].y = baseline;
    triangle.p[2].x = x0;
    triangle.p[2].y = baseline;
    lv_draw_triangle(layer, &triangle);

    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    line.p1.x = x0;
    line.p1.y = y0;
    line.p2.x = x1;
    line.p2.y = y1;
    line.color = color;
    line.width = 2;
    line.opa = LV_OPA_COVER;
    line.round_start = 1;
    line.round_end = 1;
    lv_draw_line(layer, &line);
}

static void draw_cursor(metric_view *m,lv_layer_t *layer,const lv_area_t *bounds,int32_t width)
{
    if(!m->cursor_active||m->cursor_ms<m->first_ms||m->cursor_ms>m->last_ms)return;
    double fraction=m->last_ms>m->first_ms?(double)(m->cursor_ms-m->first_ms)/(double)(m->last_ms-m->first_ms):0.5;
    int32_t x=bounds->x1+4+(int32_t)(fraction*width);
    lv_draw_line_dsc_t line;lv_draw_line_dsc_init(&line);
    line.p1.x=x;line.p2.x=x;line.p1.y=bounds->y1+4;line.p2.y=bounds->y2-4;
    line.color=lv_color_hex(m->owner->text_color);line.width=1;line.opa=LV_OPA_80;
    lv_draw_line(layer,&line);
}
static void draw_threshold_line(lv_layer_t *layer,const lv_area_t *bounds,int32_t width,int32_t height,
                                int32_t baseline,const metric_view *metric,double value,uint32_t rgb,bool detail,const char *tag)
{
    if(!isfinite(value)||value<metric->minimum||value>metric->maximum)return;
    double ratio=axis_ratio(metric,0,value);int32_t y=baseline-(int32_t)(ratio*height);
    lv_draw_line_dsc_t line;lv_draw_line_dsc_init(&line);line.color=lv_color_hex(rgb);line.width=1;line.opa=LV_OPA_80;
    int32_t x0=bounds->x1+4,x1=bounds->x1+4+width;
    for(int32_t x=x0;x<x1;x+=10){line.p1.x=x;line.p2.x=x+5<x1?x+5:x1;line.p1.y=y;line.p2.y=y;lv_draw_line(layer,&line);}
    if(detail){char text[32],num[20];format_number(value,num,sizeof(num));snprintf(text,sizeof(text),"%s %s",tag,num);
        lv_draw_label_dsc_t label;lv_draw_label_dsc_init(&label);label.font=font_for(12);label.text=text;label.text_local=1;label.color=lv_color_hex(rgb);label.opa=LV_OPA_COVER;
        lv_area_t area={x0+3,y-14,x0+78,y-1};lv_draw_label(layer,&label,&area);}
}
static void custom_plot_draw(lv_event_t *event)
{
    metric_view *metric = (metric_view *)lv_event_get_user_data(event);
    if (!metric || metric->valid_count < 1 || metric->maximum <= metric->minimum) return;
    lv_obj_t *object = (lv_obj_t *)lv_event_get_target(event);
    lv_area_t bounds;
    lv_obj_get_coords(object, &bounds);
    int margin=axis_margin(metric,&bounds);
    lv_area_t outer=bounds;
    bounds.x1+=margin-4;bounds.x2-=margin-4;
    int32_t width = bounds.x2 - bounds.x1 - 8;
    int32_t height = bounds.y2 - bounds.y1 - 8;
    if (width < 4 || height < 4) return;

    lv_layer_t *layer = lv_event_get_layer(event);
    int32_t baseline = bounds.y2 - 4;
    bool detail=object==metric->detail_custom_plot;
    if(metric->right_unit[0]&&margin>4){
        /* Actual independent tick labels at the same vertical grid levels. */
        for(unsigned a=0;a<2;a++)for(unsigned tick=0;tick<3;tick++){
            double lo=a?metric->right_min:metric->minimum,hi=a?metric->right_max:metric->maximum;
            double f=tick/2.0;char text[24];
            if(!(a?metric->right_valid:metric->left_valid))copy_text(text,sizeof(text),"--",NULL);
            else snprintf(text,sizeof(text),"%.3g",hi*(1-f)+lo*f);
            int32_t y=bounds.y1+4+(int32_t)(height*f);
            if(y>outer.y2-13)y=outer.y2-13;
            lv_area_t box={a?outer.x2-margin+4:outer.x1+1,y,a?outer.x2-1:outer.x1+margin-5,y+13};
            lv_draw_label_dsc_t label;lv_draw_label_dsc_init(&label);label.font=font_for(12);label.text=text;label.text_local=1;
            label.color=lv_color_hex(metric->owner->disabled_color);label.align=a?LV_TEXT_ALIGN_LEFT:LV_TEXT_ALIGN_RIGHT;label.opa=LV_OPA_COVER;
            lv_draw_label(layer,&label,&box);
        }
        for(unsigned tick=0;tick<3;tick++){
            lv_draw_line_dsc_t grid;lv_draw_line_dsc_init(&grid);int32_t y=bounds.y1+4+(int32_t)(height*tick/2);
            grid.p1.x=bounds.x1+4;grid.p2.x=bounds.x2-4;grid.p1.y=y;grid.p2.y=y;grid.width=1;grid.opa=LV_OPA_30;grid.color=lv_color_hex(metric->owner->disabled_color);lv_draw_line(layer,&grid);
        }
    }
    if(metric->warning_set)draw_threshold_line(layer,&bounds,width,height,baseline,metric,metric->warning_threshold,0xE9A84Au,detail,tr(metric->owner->host,MD_TR("chart.tag_warning"),"警告"));
    if(metric->critical_set)draw_threshold_line(layer,&bounds,width,height,baseline,metric,metric->critical_threshold,0xF87171u,detail,tr(metric->owner->host,MD_TR("chart.tag_critical"),"严重"));
    if(metric->chart_type==MD_CHART_BAR){
        /* Bounded timestamp buckets. Choose latest sample in each bucket; no
         * synthetic values, no solid block when native chart is overcrowded. */
        uint32_t bins=(uint32_t)width/(metric->series_count*4u+3u);
        if(bins>24) bins=24;
        if(bins<1) bins=1;
        for(uint32_t series=0;series<metric->series_count;++series){
            if(detail&&!shown_in_detail(metric,series))continue;
            int latest[24];for(uint32_t b=0;b<bins;++b) latest[b]=-1;
            for(uint32_t i=0;i<metric->series_sample_count[series];++i){
                const z3n_global_sample *sample=&metric->samples[series][i];
                uint32_t b=0;
                if(metric->last_ms>metric->first_ms){
                    double f=(double)(sample->time_ms-metric->first_ms)/(double)(metric->last_ms-metric->first_ms);
                    b=(uint32_t)(f*bins);if(b>=bins)b=bins-1;
                }
                if(latest[b]<0||sample->time_ms>=metric->samples[series][latest[b]].time_ms)latest[b]=(int)i;
            }
            for(uint32_t b=0;b<bins;++b){
                int32_t x,y;
                if(latest[b]<0||!sample_point(metric,series,(uint32_t)latest[b],&bounds,width,height,&x,&y))continue;
                int32_t group0=bounds.x1+4+(int32_t)((uint64_t)b*width/bins);
                int32_t group1=bounds.x1+4+(int32_t)((uint64_t)(b+1)*width/bins);
                int32_t barw=(group1-group0-2)/(int32_t)metric->series_count;
                if(barw<1)barw=1;
                int32_t left=group0+1+(int32_t)series*barw;
                if(left>=group1)continue;
                int32_t right=left+barw-2;if(right<left)right=left;if(right>=group1)right=group1-1;
                double zero_ratio=axis_ratio(metric,series,0.0);
                if(zero_ratio<0)zero_ratio=0;
                if(zero_ratio>1)zero_ratio=1;
                int32_t z=baseline-(int32_t)(zero_ratio*height);
                lv_area_t rect={left,y<z?y:z,right,y<z?z:y};
                lv_draw_rect_dsc_t bar;lv_draw_rect_dsc_init(&bar);
                bar.bg_color=series_color(metric,series);bar.bg_opa=LV_OPA_90;
                lv_draw_rect(layer,&bar,&rect);
            }
        }
        if(detail)draw_cursor(metric,layer,&bounds,width);
        return;
    }
    for (uint32_t series = 0; series < metric->series_count; ++series) {
        if(detail&&!shown_in_detail(metric,series))continue;
        lv_color_t color = series_color(metric,series);
        int32_t previous_x = 0;
        int32_t previous_y = 0;
        bool previous_valid = false;
        for (uint32_t i = 0; i < metric->series_sample_count[series]; ++i) {
            int32_t x = 0;
            int32_t y = 0;
            bool valid = sample_point(metric, series, i, &bounds, width, height, &x, &y);
            if (!valid) {
                previous_valid = false;
                continue;
            }
            if(previous_valid && x<previous_x)previous_valid=false;
            if (metric->chart_type == MD_CHART_AREA && previous_valid) {
                draw_area_segment(layer, previous_x, previous_y, x, y, baseline, color);
            } else if (metric->chart_type == MD_CHART_LINE && previous_valid) {
                lv_draw_line_dsc_t line;
                lv_draw_line_dsc_init(&line);
                line.p1.x = previous_x; line.p1.y = previous_y;
                line.p2.x = x; line.p2.y = y;
                line.color = color; line.opa = LV_OPA_COVER; line.width = 2;
                lv_draw_line(layer, &line);
            } else if (metric->chart_type == MD_CHART_SCATTER) {
                lv_draw_rect_dsc_t point;
                lv_draw_rect_dsc_init(&point);
                point.bg_color = color;
                point.bg_opa = LV_OPA_COVER;
                point.radius = 3;
                lv_area_t rect = {x - 2, y - 2, x + 2, y + 2};
                lv_draw_rect(layer, &point, &rect);
            }
            previous_x = x;
            previous_y = y;
            previous_valid = true;
        }
    }
    if(detail)draw_cursor(metric,layer,&bounds,width);
}

static bool valid_field_name(const char *field)
{
    if (!field || !*field) return false;
    for (const unsigned char *p = (const unsigned char *)field; *p; ++p) {
        if (!( (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
               (*p >= '0' && *p <= '9') || *p == '_' || *p == '-' || *p == '.' ))
            return false;
    }
    return true;
}

/* A card has exactly one field. Never interpret legacy CSV or silently
 * fall back to a different field when the explicit configuration is invalid. */
static void parse_single_field(metric_view *metric, const char *field)
{
    metric->series_count = 0;
    memset(metric->series_fields, 0, sizeof(metric->series_fields));
    metric->field[0] = 0;
    if (!field || strlen(field) >= sizeof(metric->field) || !valid_field_name(field)) return;
    copy_text(metric->field, sizeof(metric->field), field, NULL);
    copy_text(metric->series_fields[0], MD_TEXT_CAP, field, NULL);
    metric->series_count = 1;
}

static int create_metric_view(monitoring_ui *ui, metric_view *metric, unsigned index,
                              lv_obj_t *card_parent, lv_obj_t *detail_parent)
{
    metric->owner = ui;
    metric->index = index;
    metric->minimum = 0.0;
    metric->maximum = 100.0;
    metric->chart_type = index == 2 ? MD_CHART_AREA : index == 3 ? MD_CHART_BAR : MD_CHART_LINE;
    memcpy(metric->series_rgb,series_colors,sizeof(metric->series_rgb));
    parse_single_field(metric, default_fields[index]);
    copy_text(metric->label, sizeof(metric->label), NULL, tr(ui->host,default_labels[index].key,default_labels[index].fallback));

    metric->card_tile = lv_obj_create(card_parent);
    metric->card_title = lv_label_create(metric->card_tile);
    metric->card_value = lv_label_create(metric->card_tile);
    metric->card_unit = lv_label_create(metric->card_tile);
    metric->card_arc = lv_arc_create(metric->card_tile);
    metric->card_plot = lv_obj_create(metric->card_tile);

    metric->detail_tile = lv_obj_create(detail_parent);
    metric->detail_title = lv_label_create(metric->detail_tile);
    metric->detail_value = lv_label_create(metric->detail_tile);
    metric->detail_unit = lv_label_create(metric->detail_tile);
    metric->detail_chart = lv_chart_create(metric->detail_tile);
    metric->detail_custom_plot = lv_obj_create(metric->detail_tile);
    metric->detail_arc = lv_arc_create(metric->detail_tile);
    metric->detail_history_hint = lv_label_create(metric->detail_tile);

    if (!metric->card_tile || !metric->card_title || !metric->card_value ||
        !metric->card_unit || !metric->card_arc || !metric->card_plot || !metric->detail_tile ||
        !metric->detail_title || !metric->detail_value || !metric->detail_unit ||
        !metric->detail_chart || !metric->detail_custom_plot || !metric->detail_arc ||
        !metric->detail_history_hint) return Z3N_FAILED;
    for (uint32_t series = 0; series < MD_SERIES_MAX; ++series) {
        metric->card_legend[series] = lv_label_create(metric->card_tile);
        if (!metric->card_legend[series]) return Z3N_FAILED;
        set_hidden(metric->card_legend[series],true);
        metric->detail_legend[series] = lv_label_create(metric->detail_tile);
        if (!metric->detail_legend[series]) return Z3N_FAILED;
        lv_label_set_text(metric->detail_legend[series], "");
        set_hidden(metric->detail_legend[series], true);
        lv_obj_set_clickable(metric->detail_legend[series],true);
        if(!lv_obj_add_event_cb(metric->detail_legend[series],legend_click,LV_EVENT_CLICKED,metric))return Z3N_FAILED;
    }

    metric->card_status=lv_label_create(metric->card_tile);
    metric->detail_status=lv_label_create(metric->detail_tile);
    metric->detail_stats=lv_label_create(metric->detail_tile);
    metric->detail_range=lv_label_create(metric->detail_tile);
    if(!metric->card_status || !metric->detail_status || !metric->detail_stats || !metric->detail_range) return Z3N_FAILED;
    lv_obj_set_style_text_align(metric->card_status,LV_TEXT_ALIGN_RIGHT,0);
    lv_obj_set_style_text_align(metric->detail_status,LV_TEXT_ALIGN_RIGHT,0);
    lv_label_set_text(metric->card_title, metric->label);
    lv_label_set_text(metric->detail_title, metric->label);
    lv_label_set_text(metric->card_value, "--");
    lv_label_set_text(metric->detail_value, "--");
    lv_label_set_text(metric->card_unit, "");
    lv_label_set_text(metric->detail_unit, "");
    lv_label_set_text(metric->detail_history_hint, tr(ui->host,MD_TR("state.no_history"),"无历史样本"));

    lv_obj_set_scrollable(metric->card_tile, false);
    lv_obj_set_scrollable(metric->card_plot, false);
    lv_obj_set_clickable(metric->card_plot, false);
    lv_obj_set_clickable(metric->card_arc, false);
    lv_obj_set_clickable(metric->detail_arc, false);
    lv_obj_set_clickable(metric->detail_chart, false);
    lv_obj_set_clickable(metric->detail_custom_plot, true);
    if(!lv_obj_add_event_cb(metric->detail_custom_plot,plot_click,LV_EVENT_CLICKED,metric))return Z3N_FAILED;
    lv_obj_set_scrollable(metric->detail_tile, false);
    lv_obj_set_scrollable(metric->detail_chart, false);
    lv_obj_set_scrollable(metric->detail_custom_plot, false);
    lv_obj_set_style_bg_opa(metric->card_arc, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_set_style_bg_opa(metric->detail_arc, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_arc_set_rotation(metric->card_arc, 0);
    lv_arc_set_rotation(metric->detail_arc, 0);
    lv_arc_set_range(metric->card_arc, 0, 100);
    lv_arc_set_range(metric->detail_arc, 0, 100);

    lv_chart_set_type(metric->detail_chart, LV_CHART_TYPE_LINE);
    lv_chart_set_point_count(metric->detail_chart, MD_HISTORY_MAX);
    lv_chart_set_axis_range(metric->detail_chart, LV_CHART_AXIS_PRIMARY_Y, 0, 1000);
    lv_chart_set_update_mode(metric->detail_chart, LV_CHART_UPDATE_MODE_SHIFT);
    lv_chart_set_div_line_count(metric->detail_chart, 3, 4);
    for (uint32_t series = 0; series < MD_SERIES_MAX; ++series) {
        metric->detail_series[series] = lv_chart_add_series(metric->detail_chart,
            lv_color_hex(series_colors[series]), LV_CHART_AXIS_PRIMARY_Y);
        if (!metric->detail_series[series]) return Z3N_FAILED;
        lv_chart_set_all_values(metric->detail_chart, metric->detail_series[series], LV_CHART_POINT_NONE);
    }
    if (!lv_obj_add_event_cb(metric->card_plot, custom_plot_draw, LV_EVENT_DRAW_MAIN, metric) ||
        !lv_obj_add_event_cb(metric->detail_custom_plot, custom_plot_draw, LV_EVENT_DRAW_MAIN, metric))
        return Z3N_FAILED;
    set_hidden(metric->card_plot, true);
    set_hidden(metric->detail_custom_plot, true);
    set_hidden(metric->detail_arc, true);
    set_hidden(metric->detail_history_hint, false);
    return Z3N_OK;
}

static void layout_metric(metric_view *metric, int32_t x, int32_t y,
                          int32_t width, int32_t height, bool detail)
{
    lv_obj_t *tile = detail ? metric->detail_tile : metric->card_tile;
    lv_obj_set_pos(tile, x, y);
    lv_obj_set_size(tile, width, height);

    bool wide = width >= 300;
    if (!detail) {
        metric->card_x=x;metric->card_y=y;
        metric->card_width=width;metric->card_height=height;
        bool arc = metric->chart_type == MD_CHART_GAUGE || metric->chart_type == MD_CHART_RING;
        metric->card_plot_fits = width >= 120 && height >= 105;
        int32_t value_w=width-20;
        int32_t arc_size=height-42;
        if(arc_size>width/2-12)arc_size=width/2-12;
        if(arc_size>180)arc_size=180;
        if(arc_size<20)arc_size=20;
        if(arc && metric->card_plot_fits)value_w=width-arc_size-24;
        label_geometry(metric->card_title,10,8,width-(width>=190?78:20),22,wide?20:16);
        label_geometry(metric->card_status,width-64,10,54,18,12);
        set_hidden(metric->card_status,width<190 || height<48);
        label_geometry(metric->card_value,10,34,value_w,height>=100?44:28,wide?36:height>=95?28:20);
        label_geometry(metric->card_unit,10,height>=100?78:62,value_w,18,12);
        set_hidden(metric->card_unit,height<80);
        lv_obj_set_pos(metric->card_arc,width-arc_size-12,(height-arc_size)/2+9);
        lv_obj_set_size(metric->card_arc,arc_size,arc_size);
        int32_t plot_y=metric->series_count>1?120:98;
        int32_t legend_w=(width-20)/(int32_t)(metric->series_count?metric->series_count:1);
        for(uint32_t j=0;j<MD_SERIES_MAX;++j){label_geometry(metric->card_legend[j],10+(int32_t)j*legend_w,98,legend_w-2,18,12);set_hidden(metric->card_legend[j],metric->series_count<2||j>=metric->series_count||height<150);}
        lv_obj_set_pos(metric->card_plot,10,plot_y);
        lv_obj_set_size(metric->card_plot,width>20?width-20:1,height>plot_y+10?height-plot_y-10:1);
        metric->card_plot_fits = arc ? width>=140 && height>=100 : width>=120 && height>=(metric->series_count>1?150:135);
        update_chart_visibility(metric);
        return;
    }
    metric->detail_x=x;metric->detail_y=y;
    metric->detail_width=width;metric->detail_height=height;
    label_geometry(metric->detail_title,12,8,width*2/3-14,24,20);
    label_geometry(metric->detail_status,width*2/3,11,width/3-12,18,12);
    label_geometry(metric->detail_value,12,34,width-24,42,wide?36:28);
    label_geometry(metric->detail_unit,12,76,width-24,19,14);
    metric->detail_stats_fit = height >= 170 && width >= 190;
    int32_t legend_y=height>=170?99:82;
    int32_t legend_width=(width-24)/(int32_t)(metric->series_count?metric->series_count:1);
    for(uint32_t series=0;series<MD_SERIES_MAX;++series)
        label_geometry(metric->detail_legend[series],12+(int32_t)series*legend_width,legend_y,legend_width-3,25,12);
    int32_t plot_y=legend_y+29;
    int32_t footer=metric->detail_stats_fit?48:8;
    int32_t plot_height=height-plot_y-footer;
    if(plot_height<1) plot_height=1;
    lv_obj_set_pos(metric->detail_chart,10,plot_y);
    lv_obj_set_size(metric->detail_chart,width-20,plot_height);
    lv_obj_set_pos(metric->detail_custom_plot,10,plot_y);
    lv_obj_set_size(metric->detail_custom_plot,width-20,plot_height);
    label_geometry(metric->detail_history_hint,12,plot_y+2,width-24,20,12);
    label_geometry(metric->detail_stats,12,height-43,width-24,18,12);
    label_geometry(metric->detail_range,12,height-23,width-24,18,12);
    set_hidden(metric->detail_stats,!metric->detail_stats_fit);
    set_hidden(metric->detail_range,!metric->detail_stats_fit);
    int32_t arc_size=plot_height-4;
    if(arc_size>width-28) arc_size=width-28;
    if(arc_size>150) arc_size=150;
    if(arc_size<1) arc_size=1;
    lv_obj_set_size(metric->detail_arc,arc_size,arc_size);
    lv_obj_set_pos(metric->detail_arc,(width-arc_size)/2,plot_y+(plot_height-arc_size)/2);
}

static void layout_view(monitoring_ui *ui, lv_obj_t *root, lv_obj_t *header,
                        int32_t width, int32_t height, bool detail)
{
    if (!root || !header || width <= 0 || height <= 0) return;
    lv_obj_set_size(root,width,height);
    lv_obj_set_style_pad_all(root,0,0);
    lv_obj_t *status=detail?ui->detail_status:ui->card_status;
    bool status_fit=detail && width>=200 && height>=120;
    if(detail) ui->detail_status_fit=status_fit; else ui->card_status_fit=false;
    int32_t status_w=116;
    label_geometry(header,10,5,width-(status_fit?status_w+24:20),30,detail?24:20);
    label_geometry(status,width-status_w-10,6,status_w,28,12);
    lv_obj_set_style_text_align(status,LV_TEXT_ALIGN_CENTER,0);
    set_hidden(header,!detail && ui->enabled);
    set_hidden(status,!status_fit||!ui->enabled);
    int32_t gap=detail?6:0;
    int32_t top=detail?38:0;
    int32_t tile_width=width-gap*2;
    int32_t tile_height=height-top-gap*2;
    if(tile_width<1)tile_width=1;
    if(tile_height<1)tile_height=1;
    layout_metric(&ui->metric[0],gap,top+gap,tile_width,tile_height,detail);
}

static void update_summary(monitoring_ui *ui)
{
    char text[64];
    snprintf(text,sizeof(text),tr(ui->host,MD_TR("summary.points"),"%u 个点"),ui->history_points);
    lv_label_set_text(ui->card_status,text);
    lv_label_set_text_fmt(ui->detail_status,"%s %s",text,LV_SYMBOL_RIGHT);
    set_hidden(ui->card_header,ui->enabled);
    set_hidden(ui->card_status,true);
    set_hidden(ui->detail_status,!ui->enabled||!ui->detail_status_fit);
}

static void refresh_one_history(monitoring_ui *ui, metric_view *metric)
{
    if (!ui || !metric || !ui->full_host || !ui->full_host->base.history_read) return;
    uint32_t points=ui->history_points;
    if(points<2)points=2;
    if(points>MD_HISTORY_MAX)points=MD_HISTORY_MAX;
    memset(metric->series_sample_count,0,sizeof(metric->series_sample_count));
    memset(metric->series_valid_count,0,sizeof(metric->series_valid_count));
    metric->sample_count=metric->valid_count=0;
    metric->minimum=HUGE_VAL;metric->maximum=-HUGE_VAL;
    metric->right_min=HUGE_VAL;metric->right_max=-HUGE_VAL;
    metric->right_valid=metric->left_valid=false;
    metric->history_status=Z3N_OK;metric->first_ms=UINT64_MAX;metric->last_ms=0;
    metric->primary_count=0;metric->primary_min=HUGE_VAL;metric->primary_max=-HUGE_VAL;metric->primary_mean=0.0;
    uint64_t newest=0;
    /* Fetch each independently-bound Resource/field first. */
    for(uint32_t series=0;series<metric->series_count;series++){
        uint32_t count=0;z3n_global_sample *samples=metric->samples[series];
        memset(samples,0,sizeof(metric->samples[series]));
        int rc=ui->full_host->base.history_read(ui->host->context,metric->source_slots[series],metric->series_fields[series],samples,points,&count);
        if(rc!=Z3N_OK||count>points){metric->history_status=rc==Z3N_OK?Z3N_INVALID:rc;metric->series_sample_count[series]=0;continue;}
        metric->series_sample_count[series]=count;
        for(uint32_t i=0;i<count;i++)if(samples[i].time_ms>newest)newest=samples[i].time_ms;
    }
    uint64_t window_ms=(uint64_t)metric->time_window_seconds*1000u;
    uint64_t window_start=metric->time_window_seconds&&newest>window_ms?newest-window_ms:0;
    /* Apply one common time window to all series; preserve invalid/session markers. */
    for(uint32_t series=0;series<metric->series_count;series++){
        z3n_global_sample *samples=metric->samples[series];uint32_t count=metric->series_sample_count[series],write=0;
        for(uint32_t i=0;i<count;i++)if(samples[i].time_ms>=window_start){if(write!=i)samples[write]=samples[i];write++;}
        metric->series_sample_count[series]=write;
        if(write>metric->sample_count)metric->sample_count=write;
        for(uint32_t i=0;i<write;i++){
            const z3n_global_sample *sample=&samples[i];
            if(sample->time_ms<metric->first_ms)metric->first_ms=sample->time_ms;
            if(sample->time_ms>metric->last_ms)metric->last_ms=sample->time_ms;
            if(!sample_valid(sample))continue;
            metric->series_valid_count[series]++;metric->valid_count++;
            if(series==0){metric->primary_count++;if(sample->value<metric->primary_min)metric->primary_min=sample->value;if(sample->value>metric->primary_max)metric->primary_max=sample->value;metric->primary_mean+=(sample->value-metric->primary_mean)/metric->primary_count;}
            if(metric->axes[series]){if(sample->value<metric->right_min)metric->right_min=sample->value;if(sample->value>metric->right_max)metric->right_max=sample->value;metric->right_valid=true;}
            else{metric->left_valid=true;if(sample->value<metric->minimum)metric->minimum=sample->value;if(sample->value>metric->maximum)metric->maximum=sample->value;}
        }
    }
    if(metric->first_ms==UINT64_MAX)metric->first_ms=metric->last_ms=0;
    if(metric->minimum==HUGE_VAL||metric->maximum==-HUGE_VAL){metric->minimum=0.0;metric->maximum=100.0;}
    if(!metric->right_valid){metric->right_min=0;metric->right_max=100;}
    for(unsigned axis=0;axis<2;axis++){
        double *lo=axis?&metric->right_min:&metric->minimum,*hi=axis?&metric->right_max:&metric->maximum;
        const char *unit=axis?metric->right_unit:metric->unit;
        if(!strcmp(unit,"%")&&*lo>=0&&*hi<=100){*lo=0;*hi=100;}
        if(!strcmp(unit,"Mbps")||metric->chart_type==MD_CHART_BAR)*lo=fmin(0,*lo);
        if(metric->chart_type==MD_CHART_BAR)*hi=fmax(0,*hi);
        if(*hi<=*lo){double delta=fmax(1.0,fabs(*lo)*.01),low=*lo-delta,high=*hi+delta;if(isfinite(low))*lo=low;if(isfinite(high))*hi=high;}
    }
    if(metric->left_fixed){metric->minimum=metric->fixed_left_min;metric->maximum=metric->fixed_left_max;}
    if(metric->right_fixed&&metric->right_unit[0]){metric->right_min=metric->fixed_right_min;metric->right_max=metric->fixed_right_max;}
    /* Everything above also feeds the card mini-plot (custom_plot_draw reads
     * the samples). The writes below touch only the detail tree: while the
     * host keeps it hidden, skip the label/chart replay and mark dirty; the
     * history timer runs one catch-up refresh once the detail is shown. */
    if(ui->detail_root && lv_obj_has_flag(ui->detail_root, LV_OBJ_FLAG_HIDDEN)){
        metric->owner->detail_dirty=true;
        lv_obj_invalidate(metric->card_plot);
        update_chart_visibility(metric);
        return;
    }
    char info[128];
    if(metric->primary_count){char lo[24],avg[24],hi[24];format_number(metric->primary_min,lo,sizeof(lo));format_number(metric->primary_mean,avg,sizeof(avg));format_number(metric->primary_max,hi,sizeof(hi));snprintf(info,sizeof(info),metric->series_count>1?tr(ui->host,MD_TR("stats.primary_minmax"),"主序列 最小 %s 平均 %s 最大 %s"):tr(ui->host,MD_TR("stats.minmax"),"最小 %s 平均 %s 最大 %s"),lo,avg,hi);}
    else copy_text(info,sizeof(info),tr(ui->host,MD_TR("stats.no_valid_history"),"无有效历史"),NULL);
    lv_label_set_text(metric->detail_stats,info);update_range_label(metric);
    int32_t min=chart_value(metric->minimum),max=chart_value(metric->maximum);if(max<=min)max=min+10;
    lv_chart_set_point_count(metric->detail_chart,points);lv_chart_set_axis_range(metric->detail_chart,LV_CHART_AXIS_PRIMARY_Y,min,max);
    for(uint32_t series=0;series<MD_SERIES_MAX;series++){
        lv_chart_series_t *chart_series=metric->detail_series[series];if(!chart_series)continue;
        lv_chart_set_all_values(metric->detail_chart,chart_series,LV_CHART_POINT_NONE);
        if(series>=metric->series_count)continue;
        uint32_t count=metric->series_sample_count[series];
        for(uint32_t i=0;i<count;i++){
            const z3n_global_sample *sample=&metric->samples[series][i];uint32_t bin=points-1;
            if(metric->last_ms>metric->first_ms){double f=(double)(sample->time_ms-metric->first_ms)/(double)(metric->last_ms-metric->first_ms);bin=(uint32_t)(f*(points-1)+0.5);if(bin>=points)bin=points-1;}
            lv_chart_set_value_by_id(metric->detail_chart,chart_series,bin,sample_valid(sample)?chart_value(sample->value):LV_CHART_POINT_NONE);
        }
    }
    lv_chart_refresh(metric->detail_chart);
    if(metric->chart_type==MD_CHART_GAUGE||metric->chart_type==MD_CHART_RING)update_arc(metric->detail_arc,metric,metric->chart_type==MD_CHART_RING);
    lv_label_set_text(metric->detail_history_hint,metric->valid_count?"":metric->history_status==Z3N_UNSUPPORTED?tr(ui->host,MD_TR("state.recorder_disabled"),"历史记录未启用"):metric->history_status==Z3N_NOT_FOUND?tr(ui->host,MD_TR("state.field_not_recorded"),"字段未记录"):tr(ui->host,MD_TR("state.no_history"),"无历史样本"));
    if((metric->chart_type==MD_CHART_GAUGE||metric->chart_type==MD_CHART_RING)&&!metric->current_valid)lv_label_set_text(metric->detail_history_hint,tr(ui->host,MD_TR("state.no_current"),"当前数值不可用"));
    lv_obj_invalidate(metric->detail_custom_plot);lv_obj_invalidate(metric->card_plot);update_chart_visibility(metric);update_detail_selection(metric);
}

static void refresh_history(monitoring_ui *ui)
{
    if (!ui) return;
    for (unsigned i = 0; i < MD_SLOT_COUNT; ++i)
        refresh_one_history(ui, &ui->metric[i]);
}

static void history_range_click(lv_event_t *event)
{
    monitoring_ui *ui=lv_event_get_user_data(event);
    if(!ui||!ui->enabled)return;
    ui->metric[0].cursor_active=false;update_detail_selection(&ui->metric[0]);
    ui->view_points=ui->history_points<60?60:ui->history_points<120?120:24;
    ui->history_points=ui->view_points;
    ui->refresh_requested=true;
    update_summary(ui);
}

static void history_timer(void *instance)
{
    monitoring_ui *ui = (monitoring_ui *)instance;
    if (!ui || !ui->enabled) return;
    ui->elapsed_ms += MD_TIMER_PERIOD_MS;
    if (!ui->refresh_requested && ui->elapsed_ms < ui->refresh_ms) {
        /* Detail became visible since the last hidden skip: replay once. */
        if (ui->detail_dirty && ui->detail_root &&
            !lv_obj_has_flag(ui->detail_root, LV_OBJ_FLAG_HIDDEN)) {
            ui->detail_dirty = false;
            refresh_history(ui);
        }
        return;
    }
    ui->refresh_requested=false;
    ui->elapsed_ms = 0;
    refresh_history(ui);
    ui->history_initialized = true;
}

static int create(const z3n_host *host, z3n_obj root, void **out)
{
    if (!host || host->abi != Z3N_ABI_FULL ||
        host->size != sizeof(z3n_full_host) || !out || !root)
        return Z3N_UNSUPPORTED;
    *out = NULL;
    const z3n_full_host *full = (const z3n_full_host *)host;
    if (!full->base.history_read || !full->base.detail_root ||
        !full->base.timer || !full->base.config_value)
        return Z3N_UNSUPPORTED;

    monitoring_ui *ui = (monitoring_ui *)calloc(1, sizeof(*ui));
    if (!ui) return Z3N_FAILED;
    *out = ui;
    ui->full_host = full;
    ui->host_v3 = &full->base;
    ui->host_v2 = &full->base;
    ui->host = host;
    ui->card_root = (lv_obj_t *)root;
    ui->detail_root = (lv_obj_t *)full->base.detail_root(host->context);
    if (!ui->detail_root) return Z3N_FAILED;
    ui->refresh_ms = 5000;
    ui->history_points = 60;
    ui->enabled = true;
    ui->background = 0x101827;
    ui->card_color = 0x1A2A40;
    ui->text_color = 0xE6EEF8;
    ui->accent_color = 0x4D9EFF;
    ui->disabled_color = 0x879AB2;
    copy_text(ui->title, sizeof(ui->title), NULL, tr(host,default_labels[0].key,default_labels[0].fallback));

    lv_obj_set_scrollable(ui->card_root, false);
    lv_obj_set_scrollable(ui->detail_root, false);
    lv_obj_set_style_bg_opa(ui->card_root, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(ui->detail_root, LV_OPA_TRANSP, LV_PART_MAIN);
    ui->card_header = lv_label_create(ui->card_root);
    ui->detail_header = lv_label_create(ui->detail_root);
    ui->disabled_label = lv_label_create(ui->detail_root);
    ui->card_disabled_label = lv_label_create(ui->card_root);
    if (!ui->card_header || !ui->detail_header || !ui->disabled_label ||
        !ui->card_disabled_label) return Z3N_FAILED;
    lv_label_set_text(ui->disabled_label, tr(host,MD_TR("state.disabled_in_settings"),"监控已在插件设置中禁用"));
    lv_label_set_text(ui->card_disabled_label, tr(host,MD_TR("state.disabled_in_settings"),"监控已在插件设置中禁用"));
    set_hidden(ui->disabled_label, true);
    set_hidden(ui->card_disabled_label, true);

    for (unsigned i = 0; i < MD_SLOT_COUNT; ++i) {
        if (create_metric_view(ui, &ui->metric[i], i, ui->card_root, ui->detail_root) != Z3N_OK)
            return Z3N_FAILED;
    }

    ui->card_status=lv_label_create(ui->card_root);
    ui->detail_status=lv_label_create(ui->detail_root);
    if(!ui->card_status||!ui->detail_status) return Z3N_FAILED;
    lv_obj_set_style_text_align(ui->card_status,LV_TEXT_ALIGN_RIGHT,0);
    lv_obj_set_style_text_align(ui->detail_status,LV_TEXT_ALIGN_RIGHT,0);
    lv_obj_set_clickable(ui->detail_status,true);
    if(!lv_obj_add_event_cb(ui->detail_status,history_range_click,LV_EVENT_CLICKED,ui))return Z3N_FAILED;
    if (full->base.timer(host->context, MD_TIMER_PERIOD_MS, history_timer, ui) != Z3N_OK)
        return Z3N_FAILED;
    return Z3N_OK;
}

static void configure(void *instance, const z3n_config *config)
{
    monitoring_ui *ui = (monitoring_ui *)instance;
    if (!ui || !config) return;
    ui->background = config->background;
    ui->card_color = config->card;
    ui->text_color = config->text;
    ui->accent_color = config->accent;
    ui->disabled_color = config->disabled;
    lv_obj_set_style_bg_color(ui->card_root, lv_color_hex(ui->background), LV_PART_MAIN);
    lv_obj_set_style_bg_color(ui->detail_root, lv_color_hex(ui->background), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(ui->card_root, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(ui->detail_root, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_width(ui->card_root, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(ui->detail_root, 0, LV_PART_MAIN);
    lv_obj_set_style_text_color(ui->card_status,lv_color_hex(ui->disabled_color),0);
    lv_obj_set_style_text_color(ui->detail_status,lv_color_hex(ui->text_color),0);
    lv_obj_set_style_bg_color(ui->detail_status,lv_color_hex(ui->card_color),0);
    lv_obj_set_style_bg_opa(ui->detail_status,LV_OPA_COVER,0);
    lv_obj_set_style_radius(ui->detail_status,6,0);
    lv_obj_set_style_pad_top(ui->detail_status,6,0);
    lv_obj_set_style_text_color(ui->card_header, lv_color_hex(ui->text_color), LV_PART_MAIN);
    lv_obj_set_style_text_color(ui->detail_header, lv_color_hex(ui->text_color), LV_PART_MAIN);
    lv_obj_set_style_text_color(ui->disabled_label, lv_color_hex(ui->disabled_color), LV_PART_MAIN);
    lv_obj_set_style_text_color(ui->card_disabled_label, lv_color_hex(ui->disabled_color), LV_PART_MAIN);
    lv_label_set_text(ui->card_header, ui->enabled ? ui->title : tr(ui->host,MD_TR("state.disabled"),"监控已禁用"));
    lv_label_set_text(ui->detail_header, ui->enabled ? tr(ui->host,MD_TR("header.history"),"历史") : tr(ui->host,MD_TR("state.disabled"),"监控已禁用"));
    lv_obj_set_pos(ui->disabled_label, 12, 40);
    lv_obj_set_size(ui->disabled_label, config->width - 24, 28);
    lv_obj_set_pos(ui->card_disabled_label, 12, 36);
    lv_obj_set_size(ui->card_disabled_label, config->width - 24, 28);
    set_hidden(ui->disabled_label, ui->enabled);
    set_hidden(ui->card_disabled_label, ui->enabled);
    for (unsigned i = 0; i < MD_SLOT_COUNT; ++i) {
        apply_metric_theme(&ui->metric[i], ui);
        update_chart_visibility(&ui->metric[i]);
        update_detail_selection(&ui->metric[i]);
    }
    layout_view(ui, ui->card_root, ui->card_header, config->width, config->height, false);
    layout_view(ui, ui->detail_root, ui->detail_header, config->width, config->height, true);
    update_summary(ui);
}

static const char *short_field(const z3n_host *host,const char *key)
{
    if(!strcmp(key,"usage_percent"))return tr(host,MD_TR("series.usage"),"用量");
    if(!strcmp(key,"temperature_c"))return tr(host,MD_TR("series.temperature"),"温度");
    if(!strcmp(key,"used_percent"))return tr(host,MD_TR("series.used"),"已用");
    if(!strcmp(key,"download_mbps"))return tr(host,MD_TR("series.download"),"下载");
    if(!strcmp(key,"upload_mbps"))return tr(host,MD_TR("series.upload"),"上传");
    if(!strcmp(key,"core0_percent"))return tr(host,MD_TR("series.core0"),"核心 0");
    if(!strcmp(key,"core1_percent"))return tr(host,MD_TR("series.core1"),"核心 1");
    return key;
}

static void update(void *instance, const z3n_state *state)
{
    (void)state;
    monitoring_ui *ui = (monitoring_ui *)instance;
    if (!ui || !ui->host_v2 || !ui->host_v3) return;

    read_text_config(ui, "title", ui->title, sizeof(ui->title), tr(ui->host,default_labels[0].key,default_labels[0].fallback));
    bool old_color_set=ui->chart_color_set;uint32_t old_color=ui->chart_color;
    read_chart_color(ui);
    if(old_color_set!=ui->chart_color_set||old_color!=ui->chart_color)apply_metric_theme(&ui->metric[0],ui);
    z3n_value enabled_value;
    ui->enabled = read_config(ui, "enabled", &enabled_value) != Z3N_OK ||
                  enabled_value.kind != Z3N_BOOL || enabled_value.as.integer != 0;
    ui->refresh_ms = read_uint_config(ui, "refresh_ms", 5000, 1000, 30000);
    uint32_t previous_points=ui->history_points;
    uint32_t cfg_points=read_uint_config(ui,"history_points",60,24,MD_HISTORY_MAX);
    if(ui->configured_points!=cfg_points){ui->configured_points=cfg_points;ui->view_points=0;}
    ui->history_points=ui->view_points?ui->view_points:cfg_points;
    z3n_state config_state;
    bool have_config_state = ui->host_v3->config_state &&
        ui->host_v3->config_state(ui->host->context, &config_state) == Z3N_OK &&
        config_state.available;
    bool config_changed = have_config_state &&
        (!ui->config_revision_known || ui->config_revision != config_state.revision);
    if (have_config_state) {
        ui->config_revision = config_state.revision;
        ui->config_revision_known = true;
    }

    lv_label_set_text(ui->card_header, ui->enabled ? ui->title : tr(ui->host,MD_TR("state.disabled"),"监控已禁用"));
    lv_label_set_text(ui->detail_header, ui->enabled ? tr(ui->host,MD_TR("header.history"),"历史") : tr(ui->host,MD_TR("state.disabled"),"监控已禁用"));
    set_hidden(ui->disabled_label, ui->enabled);
    set_hidden(ui->card_disabled_label, ui->enabled);
    if (!ui->enabled) {
        for (unsigned i = 0; i < MD_SLOT_COUNT; ++i) {
            ui->metric[i].cursor_active=false;ui->metric[i].hidden_mask=0;
            set_hidden(ui->metric[i].card_tile, true);
            set_hidden(ui->metric[i].detail_tile, true);
        }
        update_summary(ui);
        ui->history_initialized=false;
        return;
    }
    bool bindings_changed = false;
    for (unsigned i = 0; i < MD_SLOT_COUNT; ++i) {
        set_hidden(ui->metric[i].card_tile, false);
        set_hidden(ui->metric[i].detail_tile, false);
        metric_view *metric = &ui->metric[i];
        read_metric_chart_options(ui,metric);
        char fields_csv[Z3N_TEXT_CAP];
        z3n_value field_value;
        int field_rc=read_config(ui,field_config_keys[i],&field_value);
        if(field_rc==Z3N_NOT_FOUND) copy_text(fields_csv,sizeof(fields_csv),default_fields[i],NULL);
        else if(field_rc==Z3N_OK && field_value.kind==Z3N_STRING && memchr(field_value.as.text,0,sizeof(field_value.as.text)))
            copy_text(fields_csv,sizeof(fields_csv),field_value.as.text,NULL);
        else fields_csv[0]=0;
        char previous_fields[MD_SERIES_MAX][MD_TEXT_CAP];
        memcpy(previous_fields, metric->series_fields, sizeof(previous_fields));
        uint32_t previous_count = metric->series_count;
        unsigned previous_slots[MD_SERIES_MAX];memcpy(previous_slots,metric->source_slots,sizeof(previous_slots));
        memset(metric->source_slots,0,sizeof(metric->source_slots));
        uint32_t previous_rgb[MD_SERIES_MAX];memcpy(previous_rgb,metric->series_rgb,sizeof(previous_rgb));
        memcpy(metric->series_rgb,series_colors,sizeof(metric->series_rgb));
        bool old_dual=metric->dual_enabled;
        z3n_value dual;metric->dual_enabled=read_config(ui,"dual_axis",&dual)==Z3N_OK&&dual.kind==Z3N_BOOL&&dual.as.integer;
        memset(metric->axes,0,sizeof(metric->axes));metric->right_unit[0]=0;
        parse_single_field(metric, fields_csv);
        metric->overlay_invalid=false;
        uint32_t old_chart=metric->chart_type;
        metric->chart_type=read_uint_config(ui,chart_config_keys[i],MD_CHART_LINE,MD_CHART_LINE,MD_CHART_RING);
        if(metric->series_count && metric->chart_type<MD_CHART_GAUGE){
            const char *keys[]={"overlay_1","overlay_2"};char base_unit[MD_TEXT_CAP];infer_unit(metric->field,base_unit,sizeof(base_unit));
            if(!base_unit[0]&&!strcmp(metric->field,"value"))(void)read_string_field(ui,0,"unit",base_unit,sizeof(base_unit));
            for(unsigned k=0;k<2;k++){
                char extra[Z3N_TEXT_CAP],unit[MD_TEXT_CAP];read_text_config(ui,keys[k],extra,sizeof(extra),"-");
                if(!strcmp(extra,"-"))continue;
                unsigned slot_pair=read_uint_config(ui,"overlay_slots",0,0,8);
                unsigned slot=k==0?slot_pair%3:slot_pair/3;
                infer_unit(extra,unit,sizeof(unit));
                if(!unit[0]&&!strcmp(extra,"value"))(void)read_string_field(ui,slot,"unit",unit,sizeof(unit));
                bool different=strcmp(base_unit,unit)!=0;
                bool ok=valid_field_name(extra)&&strlen(extra)<MD_TEXT_CAP&&base_unit[0]&&unit[0]&&(!different||(metric->dual_enabled&&(!metric->right_unit[0]||!strcmp(metric->right_unit,unit))));
                for(unsigned j=0;j<metric->series_count;j++)if(slot==metric->source_slots[j]&&!strcmp(extra,metric->series_fields[j]))ok=false;
                if(!ok){metric->overlay_invalid=true;break;}
                uint32_t rgb=series_colors[k+1];
                (void)read_rgb(ui,k==0?"overlay_1_color":"overlay_2_color",&rgb);
                if(different){copy_text(metric->right_unit,sizeof(metric->right_unit),unit,NULL);metric->axes[metric->series_count]=1;}
                metric->source_slots[metric->series_count]=slot;
                metric->series_rgb[metric->series_count]=rgb;
                copy_text(metric->series_fields[metric->series_count++],MD_TEXT_CAP,extra,NULL);
            }
            if(metric->overlay_invalid){metric->series_count=0;metric->field[0]=0;metric->right_unit[0]=0;memset(metric->series_fields,0,sizeof(metric->series_fields));}
        }
        if (old_dual!=metric->dual_enabled || previous_count != metric->series_count || memcmp(previous_slots,metric->source_slots,sizeof(previous_slots)) || memcmp(previous_fields, metric->series_fields, sizeof(previous_fields))) {
            bindings_changed = true;metric->hidden_mask=0;metric->cursor_active=false;
        }
        if(old_chart!=metric->chart_type){bindings_changed=true;metric->hidden_mask=0;metric->cursor_active=false;}
        if(memcmp(previous_rgb,metric->series_rgb,sizeof(previous_rgb)))apply_metric_theme(metric,ui);
        bool cross=false;for(unsigned j=0;j<metric->series_count;j++)if(metric->source_slots[j])cross=true;
        for(unsigned j=0;j<metric->series_count;j++){
            if(cross){const char *name=metric->series_fields[j];const char *brief=!strcmp(name,"temperature_c")?tr(ui->host,MD_TR("series.temp"),"温度"):!strcmp(name,"power_w")?tr(ui->host,MD_TR("series.power"),"功率"):short_field(ui->host,name);snprintf(metric->series_labels[j],MD_TEXT_CAP,"S%u %.50s",metric->source_slots[j]+1,brief);}
            else copy_text(metric->series_labels[j],MD_TEXT_CAP,short_field(ui->host,metric->series_fields[j]),NULL);
        }
        for (uint32_t series = 0; series < MD_SERIES_MAX; ++series) {
            bool visible = series < metric->series_count;
            set_hidden(metric->detail_legend[series], !visible);
            if (visible) lv_label_set_text(metric->detail_legend[series], metric->series_labels[series]);
        }
        z3n_state slot_state;
        z3n_value value;
        double number = 0.0;
        memset(&slot_state,0,sizeof(slot_state));
        int slot_rc=ui->host_v2->slot_state(ui->host->context,i,&slot_state);
        bool available = slot_rc==Z3N_OK && slot_state.available && slot_state.quality==Z3N_VALID;
        bool has_value = metric->series_count > 0 && available &&
            ui->host_v2->field_at(ui->host->context, i, metric->field, &value) == Z3N_OK &&
            numeric_value(&value, &number);
        metric->current_valid = has_value;
        metric->quality_text=!metric->series_count?(metric->overlay_invalid?&quality_bad_overlay:&quality_bad_field):has_value?&quality_live:slot_rc==Z3N_NOT_FOUND?&quality_unbound:
            slot_state.quality==Z3N_STALE?&quality_stale:available?&quality_no_field:slot_state.quality==Z3N_UNKNOWN?&quality_no_data:&quality_offline;
        if (has_value) metric->current = number;

        char label[MD_TEXT_CAP] = "";
        char unit[MD_TEXT_CAP] = "";
        if (read_string_field(ui, i, "name", label, sizeof(label)) != Z3N_OK)
            copy_text(label, sizeof(label), NULL, tr(ui->host,default_labels[i].key,default_labels[i].fallback));
        infer_unit(metric->field, unit, sizeof(unit));
        if (!unit[0]) (void)read_string_field(ui, i, "unit", unit, sizeof(unit));
        copy_text(metric->label, sizeof(metric->label), title_is_default(ui->title) ? label : ui->title, tr(ui->host,default_labels[i].key,default_labels[i].fallback));
        copy_text(metric->unit, sizeof(metric->unit), unit, "");
        if(old_chart!=metric->chart_type || previous_count!=metric->series_count){
            if(metric->card_width>0 && metric->card_height>0)layout_metric(metric,metric->card_x,metric->card_y,metric->card_width,metric->card_height,false);
            if(metric->detail_width>0 && metric->detail_height>0)layout_metric(metric,metric->detail_x,metric->detail_y,metric->detail_width,metric->detail_height,true);
        }
        for(uint32_t j=0;j<metric->series_count;j++){
            char legend[MD_LEGEND_CAP],num[32];double val=0;
            z3n_state ss={0};unsigned slot=metric->source_slots[j];
            bool valid=j==0?has_value:ui->host_v2->slot_state(ui->host->context,slot,&ss)==Z3N_OK&&ss.available&&ss.quality==Z3N_VALID&&ui->host_v2->field_at(ui->host->context,slot,metric->series_fields[j],&value)==Z3N_OK&&numeric_value(&value,&val);
            if(j==0)val=number;
            if(valid)format_number(val,num,sizeof(num));else copy_text(num,sizeof(num),"--",NULL);
            snprintf(legend,sizeof(legend),"%s%s %s%s%s",metric->right_unit[0]?(metric->axes[j]?"R ":"L "):"",metric->series_labels[j],num,metric->right_unit[0]?" ":"",metric->right_unit[0]?(metric->axes[j]?metric->right_unit:metric->unit):"");
            copy_text(metric->live_legend[j],sizeof(metric->live_legend[j]),legend,"");
            lv_label_set_text(metric->card_legend[j],legend);
        }
        update_value_labels(metric);
        update_chart_visibility(metric);
        update_detail_selection(metric);
        lv_obj_invalidate(metric->card_plot);
    }
    update_summary(ui);
    if (config_changed || bindings_changed || previous_points!=ui->history_points || !ui->history_initialized || ui->refresh_requested) {
        ui->refresh_requested=false;
        refresh_history(ui);
        ui->history_initialized = true;
        if (ui->detail_root && !lv_obj_has_flag(ui->detail_root, LV_OBJ_FLAG_HIDDEN))
            ui->detail_dirty = false;
    }
}

static void destroy(void *instance)
{
    free(instance);
}

static const z3n_full_plugin plugin = {
    .base = {
        .abi = Z3N_ABI_FULL,
        .size = sizeof(z3n_full_plugin),
        .host_size = sizeof(z3n_full_host),
        .value_size = sizeof(z3n_value),
        .state_size = sizeof(z3n_state),
        .config_size = sizeof(z3n_config),
        .id = "monitoring-dashboard-ui",
        .resource_type = "sensor",
        .expandable = 1,
        .create = create,
        .configure = configure,
        .update = update,
        .destroy = destroy,
        .slot_count = MD_RESOURCE_SLOTS,
        .extra_types = {"sensor","sensor",NULL},
        .detail_tree = 1
    },
    .lvgl_build_id = Z3_LVGL_TARGET_BUILD_ID,
    .shared_obj_create = lv_obj_create
};

Z3N_EXPORT const z3n_full_plugin *z3_ui_native_entry_full(void)
{
    return &plugin;
}

#define _POSIX_C_SOURCE 200809L
#include <unistd.h>
#include <time.h>
#include "z3_style_fast.h"
#include "ic_flight.h"
/* Zero3GUI 2.2: persistent dynamic widgets and opt-in visual animations.
 * This file runs exclusively on the LVGL owner thread. Network workers must
 * submit state snapshots through the existing UI queue, never call it directly.
 */
#include "z3_free_card_lvgl.h"
#include "z3_theme_palette.h"
#include "slider_style.h"
#include "z3_fan_asset.h"
#include "z3_card_dock_layout.h"
#include "z3/widget_factory.h"
#include "z3_enum_choice_layout.h"
#include "z3_card_header_layout.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The host may export a flight-recorder; standalone SDK/test builds keep a
 * weak no-op fallback so the module has no unresolved platform symbol. */
__attribute__((weak)) unsigned long long ic_flight_mono_ms(void){struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;return (unsigned long long)t.tv_sec*1000ull+(unsigned long long)t.tv_nsec/1000000ull;}
__attribute__((weak)) void ic_flight_event(const char *fmt,...){(void)fmt;}

#define Z3_SEG_MAX 8

typedef struct z3_free_card_view z3_free_card_view_t;
typedef struct {
    z3_free_card_view_t *owner;
    unsigned index;
    int amount;
} card_action_data_t;

struct z3_free_card_view {
    lv_obj_t *root, *layer, *current_temperature, *icon_image;
    lv_obj_t *title_label, *subtitle_label;   /* 主标题(单行省略)+副标题(小字灰) */
    lv_obj_t *objects[Z3_FREE_MAX_ITEMS], *texts[Z3_FREE_MAX_ITEMS];
    lv_obj_t *slider_captions[Z3_FREE_MAX_ITEMS], *slider_values[Z3_FREE_MAX_ITEMS];
    unsigned char value_missing[Z3_FREE_MAX_ITEMS];
    lv_obj_t *slider_tracks[Z3_FREE_MAX_ITEMS];   /* detail 同款独立视觉条 */
    lv_obj_t *kind_caption[Z3_FREE_MAX_ITEMS];    /* 空调两列下拉列标题(模式/风速) */
    lv_obj_t *card_bg_image;                       /* 卡片自定义背景图(设备路径,自然色不重涂) */
    char last_bg_path[192];                        /* 已成功铺到底层的背景路径(set_bg_image 同串短路) */
    char bg_warned_path[192];                      /* 已告警过的缺失路径(只告警一次) */
    lv_obj_t *seg_buttons[Z3_FREE_MAX_ITEMS][Z3_SEG_MAX];
    lv_obj_t *seg_dropdowns[Z3_FREE_MAX_ITEMS];
    card_action_data_t events[Z3_FREE_MAX_ITEMS][Z3_SEG_MAX + 2];
    char seg_labels[Z3_FREE_MAX_ITEMS][Z3_SEG_MAX][48];
    int seg_count[Z3_FREE_MAX_ITEMS], seg_selected[Z3_FREE_MAX_ITEMS];
    int visual_value[Z3_FREE_MAX_ITEMS];
    int active, reduced_motion, available, visible[Z3_FREE_MAX_ITEMS];
    int inline_style;                 /* 0=关闭隐藏控件(默认)|2=关闭置灰禁用|3=已在模型层剔除控件 */
    int fan_running[Z3_FREE_MAX_ITEMS], fan_duration[Z3_FREE_MAX_ITEMS];
    /* reflow 结果缓存(2026-11-17 perf):几何与影响可见性的输入全同则整段跳过 */
    unsigned long long resolve_sig;
    int resolve_w, resolve_h, resolve_valid;
    z3_free_card_t model;
    z3_free_card_action_fn on_action;
    z3_free_card_asset_fn resolve_asset;
    void *user;
    z3_i18n *i18n;                 /* borrowed, optional; NULL keeps fallback text */
    z3_free_card_bg_click_fn on_bg_click;
    void *bg_user;
    struct z3_widget *host;        /* public SDK widget for font/icon queries */
};
/* Legacy ZERO3 test/product hosts link the generated Editor resources and may
 * not install a visual provider. Weak references keep those hosts working
 * while the public SDK provider remains the primary source. */
extern lv_font_t *z3_px11 __attribute__((weak));
extern lv_font_t *z3_px12 __attribute__((weak));
extern lv_font_t *z3_px13 __attribute__((weak));
extern lv_font_t *z3_px14 __attribute__((weak));
extern lv_font_t *z3_px18 __attribute__((weak));
extern lv_font_t *z3_px20 __attribute__((weak));
extern lv_font_t *z3_px24 __attribute__((weak));
extern lv_font_t *z3_px26 __attribute__((weak));
extern lv_font_t *z3_px34 __attribute__((weak));
extern lv_font_t *z3_bold24 __attribute__((weak));
extern lv_font_t *z3_bold26 __attribute__((weak));
extern lv_font_t *z3_bold62 __attribute__((weak));
extern const void *z3_power_text_23 __attribute__((weak));
static lv_font_t *weak_font(lv_font_t **slot){return slot?*slot:NULL;}
static const void *weak_asset(const void **slot){return slot?*slot:NULL;}
static lv_font_t *legacy_font(unsigned px,int emphasis){
    if(emphasis){
        if(px>=62)return weak_font(&z3_bold62);
        if(px>=26){lv_font_t *f=weak_font(&z3_px26);return f?f:weak_font(&z3_bold26);}
        return weak_font(&z3_bold24);
    }
    switch(px){
    case 11:return weak_font(&z3_px11);case 12:return weak_font(&z3_px12);case 13:return weak_font(&z3_px13);
    case 14:return weak_font(&z3_px14);case 18:return weak_font(&z3_px18);case 20:return weak_font(&z3_px20);
    case 24:return weak_font(&z3_px24);case 34:return weak_font(&z3_px34);default:
        return px>=34?weak_font(&z3_px34):px>=24?weak_font(&z3_px24):px>=18?weak_font(&z3_px18):px>=14?weak_font(&z3_px14):px>=12?weak_font(&z3_px12):weak_font(&z3_px11);
    }
}
static const lv_font_t *vf(const z3_free_card_view_t *v,unsigned px,int emphasis){
    const lv_font_t *f=(v&&v->host)?(const lv_font_t *)z3_widget_font(v->host,
        emphasis?Z3_WIDGET_FONT_EMPHASIS:Z3_WIDGET_FONT_REGULAR,px):NULL;
    if(!f)f=legacy_font(px,emphasis);
    return f?f:(const lv_font_t *)&lv_font_montserrat_14;
}
static const void *vicon(const z3_free_card_view_t *v,const char *id){
    const void *x=(v&&v->host&&id&&*id)?z3_widget_icon(v->host,id,true):NULL;
    if(!x&&id&&!strcmp(id,"z3_power_text_23"))x=weak_asset(&z3_power_text_23);
    return x;
}

/* Built-in renderer text through the plugin dictionary; v->i18n may be NULL. */
static const char *fc_tr(z3_free_card_view_t *v,const char *key,const char *fallback){
    return z3_tr(v?v->i18n:NULL,key,fallback);
}

static z3_theme_palette_t palette(void) {
    const z3_theme_palette_t *p=z3_theme_current();
    z3_theme_palette_t fallback;
    if(p)return *p;
    z3_theme_preset("light",&fallback);return fallback;
}

/* free_card 视图默认字体无中文字形——label 统一取编辑器 CJK 字体:
 * 标题/大字 px18,副标/状态 px14;拿不到时回退默认(英文仍可显示) */
static const lv_font_t *fc_cjk(const z3_free_card_view_t *v,int small){
    return vf(v,small?14:18,0);
}

static void transparent(lv_obj_t *o) {
    lv_obj_set_style_pad_all(o,0,0);
    lv_obj_set_style_border_width(o,0,0);
    lv_obj_set_style_bg_opa(o,LV_OPA_TRANSP,0);
    lv_obj_set_scrollable(o,false);
}
static void label_style(lv_obj_t *o, const char *alignment) {
    lv_text_align_t how=LV_TEXT_ALIGN_LEFT;
    if(alignment && !strcmp(alignment,"center"))how=LV_TEXT_ALIGN_CENTER;
    if(alignment && !strcmp(alignment,"right"))how=LV_TEXT_ALIGN_RIGHT;
    lv_obj_set_style_text_align(o,how,0);
}
/* 标题已经能完整放下时不要显示省略号：LVGL 的 DOTS 在宽度/字体
 * 计算有 1px 余量时也会保留 "...",看起来像名称被截断。
 * 用实际文本宽度与 label 宽度比较：放得下就 CLIP(完全显示)，
 * 真放不下才 DOTS(长名称仍给出截断提示)。 */
static void fit_title_mode(lv_obj_t *o) {
    if(!o) return;
    const char *txt=lv_label_get_text(o);
    if(!txt||!txt[0]) return;
    const lv_font_t *font=lv_obj_get_style_text_font(o,0);
    if(!font) return;
    lv_coord_t width=lv_obj_get_width(o);
    if(width<=0) return;
    lv_point_t sz;
    lv_txt_get_size(&sz,txt,font,0,0,LV_COORD_MAX,LV_TEXT_FLAG_NONE);
    lv_label_set_long_mode(o,sz.x<=width?LV_LABEL_LONG_CLIP:LV_LABEL_LONG_MODE_DOTS);
}
static void fire(lv_event_t *e) {
    card_action_data_t *d=(card_action_data_t*)lv_event_get_user_data(e);
    if(!d||!d->owner)return;
    z3_free_card_view_t *v=d->owner;
    if(!v->on_action||d->index>=v->model.count)return;
    unsigned i=d->index;
    const z3_free_item_meta_t *m=&v->model.meta[i];
    int value=d->amount;
    if(v->model.elements[i].type==HA_FL_SLIDER){
        value=(int)lv_slider_get_value(v->objects[i]);
    }else if(v->model.elements[i].type==HA_FL_SEGMENTED){
        /* Clicking a dropdown returns the item actually selected, never the
         * next cyclic option. Segmented buttons already carry exact indices. */
        if(v->seg_dropdowns[i] && lv_event_get_target(e)==v->seg_dropdowns[i])
            value=(int)lv_dropdown_get_selected(v->seg_dropdowns[i]);
        if(value<0||value>=v->seg_count[i])return;
        v->seg_selected[i]=value;
        /* Selection highlight updates without synthesizing a second action. */
    }
    const char *kind=m->action[0]?m->action:
        v->model.elements[i].type==HA_FL_SEGMENTED?"select_index":
        d->amount<0?"decrement":d->amount>0?"increment":"activate";
    v->on_action(v->user,v->model.entity_id,m->id,kind,value);
}
static void listen(lv_obj_t *obj,z3_free_card_view_t *v,unsigned i,
                   int slot,int amount,lv_event_code_t ev) {
    if(slot<0||slot>=Z3_SEG_MAX+2)return;
    card_action_data_t *d=&v->events[i][slot];
    d->owner=v;d->index=i;d->amount=amount;
    lv_obj_add_event_cb(obj,fire,ev,d);
}
/* Animations use the visual object's lifetime as their variable; they are
 * explicitly deleted before removal/rebuild to avoid use-after-free. */
static void fan_turn(void *obj,int32_t angle) {
    lv_obj_t *o=(lv_obj_t*)obj;
    if(lv_obj_check_type(o,&lv_image_class)) lv_image_set_rotation(o,angle);
    else lv_obj_set_style_transform_rotation(o,angle,0);
}
static void curtain_pose(void *obj,int32_t position) {
    lv_obj_t *root=(lv_obj_t*)obj;
    if(lv_obj_get_child_count(root)<2)return;
    int w=(int)lv_obj_get_width(root), h=(int)lv_obj_get_height(root);
    if(w<=0||h<=0)return;
    if(position<0)position=0;
    if(position>100)position=100;
    int cover=w*(100-position)/200;
    lv_obj_t *left=lv_obj_get_child(root,0),*right=lv_obj_get_child(root,1);
    lv_obj_set_pos(left,0,0);lv_obj_set_size(left,cover,h);
    lv_obj_set_pos(right,w-cover,0);lv_obj_set_size(right,cover,h);
}
static int fan_time(int speed) {
    /* speed can be 1..4 legacy steps or 0..100 HA percentage */
    if(speed<=0)return 0;
    int pct=speed<=4?speed*25:speed;
    if(pct>100)pct=100;
    return 2200-(pct*17); /* 25% -> 1775ms, 100% -> 500ms/revolution */
}
static void stop_visual(z3_free_card_view_t *v,size_t i) {
    lv_obj_t *o=v->objects[i];
    if(!o)return;
    if(v->model.elements[i].type==HA_FL_FAN){
        lv_anim_delete(o,fan_turn);
        v->fan_running[i]=0;
    } else if(v->model.elements[i].type==HA_FL_CURTAIN){
        lv_anim_delete(o,curtain_pose);
    }
}
static void update_visual(z3_free_card_view_t *v,size_t i,int old_value,int animated) {
    lv_obj_t *o=v->objects[i];
    if(!o)return;
    ha_fl_type_t type=v->model.elements[i].type;
    if(type==HA_FL_FAN){
        int duration=(v->active && v->model.is_on && v->visible[i] && !v->reduced_motion)?fan_time(v->visual_value[i]):0;
        if(duration==0){stop_visual(v,i);fan_turn(o,0);return;}
        if(v->fan_running[i] && duration==v->fan_duration[i])return;
        stop_visual(v,i);
        lv_anim_t a;lv_anim_init(&a);
        lv_anim_set_var(&a,o);lv_anim_set_exec_cb(&a,fan_turn);
        lv_anim_set_values(&a,0,3600);lv_anim_set_duration(&a,(uint32_t)duration);
        lv_anim_set_repeat_count(&a,LV_ANIM_REPEAT_INFINITE);
        lv_anim_set_path_cb(&a,lv_anim_path_linear);
        lv_anim_start(&a);
        v->fan_running[i]=1;v->fan_duration[i]=duration;
    }else if(type==HA_FL_CURTAIN){
        int dest=v->visual_value[i];
        if(dest<0)dest=0;
        if(dest>100)dest=100;
        lv_anim_delete(o,curtain_pose);
        if(!animated||!v->active||!v->visible[i]||v->reduced_motion||old_value==dest){
            curtain_pose(o,dest);return;
        }
        lv_anim_t a;lv_anim_init(&a);
        lv_anim_set_var(&a,o);lv_anim_set_exec_cb(&a,curtain_pose);
        lv_anim_set_values(&a,old_value,dest);
        int diff=abs(dest-old_value);
        lv_anim_set_duration(&a,(uint32_t)(180+diff*4));
        lv_anim_start(&a);
    }
}
static void setup_seg_colors(z3_free_card_view_t *v,size_t i) {
    z3_theme_palette_t p=palette();
    if(v->seg_dropdowns[i]){
        lv_obj_t *dd=v->seg_dropdowns[i];
        lv_obj_set_style_bg_color(dd,lv_color_hex(p.card_alt),LV_PART_MAIN);
        z3_style_text_color(dd,lv_color_hex(p.ink),LV_PART_MAIN);
        lv_obj_set_style_radius(dd,p.control_radius,LV_PART_MAIN);
        lv_obj_set_style_border_width(dd,1,LV_PART_MAIN);
        lv_obj_set_style_border_color(dd,lv_color_hex(z3_theme_domain_color(&p,v->model.domain)),LV_PART_MAIN);
        lv_obj_set_style_pad_left(dd,10,LV_PART_MAIN);
        lv_obj_t *list=lv_dropdown_get_list(dd);
        if(list){
            lv_obj_set_style_bg_color(list,lv_color_hex(p.card_alt),LV_PART_MAIN);
            z3_style_text_color(list,lv_color_hex(p.ink),LV_PART_MAIN);
            lv_obj_set_style_min_height(list,44,0);
        }
    }
    for(int j=0;j<v->seg_count[i];j++){
        lv_obj_t *b=v->seg_buttons[i][j];if(!b)continue;
        int sel=j==v->seg_selected[i];
        lv_obj_set_style_bg_color(b,lv_color_hex(sel?p.active_tint:p.control_bg),0);
        lv_obj_set_style_radius(b,p.control_radius,0);
        z3_style_text_color(b,lv_color_hex(sel?z3_theme_domain_color(&p,v->model.domain):p.control_fg),0);
        lv_obj_set_style_pad_all(b,0,0);
        lv_obj_set_style_border_width(b,1,0);
        lv_obj_set_style_border_color(b,lv_color_hex(sel?z3_theme_domain_color(&p,v->model.domain):p.border),0);
        if(lv_obj_get_child_count(b)){
            z3_style_text_color(lv_obj_get_child(b,0),lv_color_hex(sel?z3_theme_domain_color(&p,v->model.domain):p.control_fg),0);
        }
    }
}
/* Build/rebuild selectable options only when the option set really changes.
 * Unknown options (count=0) never result in fabricated control commands. */
static int set_options_i(z3_free_card_view_t *v,size_t i,
                         const char *const *labels,int n,int selected) {
    if(v->model.elements[i].type!=HA_FL_SEGMENTED||n<0||n>Z3_SEG_MAX)return -1;
    int changed=n!=v->seg_count[i];
    for(int j=0;j<n;j++){
        if(!labels||!labels[j]||strlen(labels[j])>=sizeof(v->seg_labels[i][j]))return -1;
        if(strcmp(labels[j],v->seg_labels[i][j]))changed=1;
    }
    if(n>0&&(selected<0||selected>=n))selected=0;
    else if(n==0)selected=-1;
    v->seg_selected[i]=selected;
    if(n==0 && lv_obj_get_child_count(v->objects[i])==0)changed=1;
    if(!changed){
        if(v->seg_dropdowns[i] && selected>=0)lv_dropdown_set_selected(v->seg_dropdowns[i],(uint32_t)selected);
        setup_seg_colors(v,i);return 0;
    }
    lv_obj_t *root=v->objects[i];if(!root)return -1;
    lv_obj_clean(root);
    v->seg_dropdowns[i]=NULL;
    for(int j=0;j<Z3_SEG_MAX;j++){v->seg_buttons[i][j]=NULL;v->seg_labels[i][j][0]=0;}
    v->seg_count[i]=n;
    if(n==0){
        lv_obj_t *txt=lv_label_create(root);z3_style_text_font(txt,fc_cjk(v,1),0);
        lv_label_set_text(txt,fc_tr(v,"plugin.entity-ui.card.no_options","选项不可用"));lv_obj_center(txt);
        z3_style_text_color(txt,lv_color_hex(palette().muted),0);
        return 0;
    }
    for(int j=0;j<n;j++){
        snprintf(v->seg_labels[i][j],sizeof(v->seg_labels[i][j]),"%s",labels[j]);
        lv_obj_t *b=lv_button_create(root);v->seg_buttons[i][j]=b;
        lv_obj_t *txt=lv_label_create(b);z3_style_text_font(txt,fc_cjk(v,1),0);lv_label_set_text(txt,v->seg_labels[i][j]);
        lv_label_set_long_mode(txt,LV_LABEL_LONG_CLIP);lv_obj_center(txt);
        listen(b,v,(unsigned)i,2+j,j,LV_EVENT_CLICKED);
    }
    setup_seg_colors(v,i);
    return 1; /* option schema changed; geometry requires reflow */
}
/* 段控下拉的展开列表是独立弹层,不继承按钮字体;打开时补 CJK */
static void seg_dd_font_cb(lv_event_t *e){
    z3_free_card_view_t *v=lv_event_get_user_data(e);
    lv_obj_t *list=lv_dropdown_get_list(lv_event_get_target(e));
    if(list)z3_style_text_font(list,fc_cjk(v,1),LV_PART_MAIN);
}
static void layout_seg(z3_free_card_view_t *v,size_t i,int w,int h){
    int n=v->seg_count[i];
    if(n<=0||w<60||h<44)return;
    const int gap=3;
    /* All visible options need >=56px, otherwise select by dropdown.
     * No click-to-cycle control exists in either branch. */
    const int dropdown=z3_choice_layout(w,n)==Z3_CHOICE_DROPDOWN;
    lv_obj_t *root=v->objects[i];
    if(dropdown && !v->seg_dropdowns[i]){
        char options[Z3_SEG_MAX*50]={0};
        for(int j=0;j<n;j++){
            if(j)strcat(options,"\n");
            strcat(options,v->seg_labels[i][j]);
        }
        lv_obj_clean(root);
        for(int j=0;j<n;j++)v->seg_buttons[i][j]=NULL;
        lv_obj_t *dd=lv_dropdown_create(root);
        v->seg_dropdowns[i]=dd;
        /* 按钮与展开列表都要 CJK:主题默认拉丁字体渲染中文档位出豆腐块 */
        z3_style_text_font(dd,fc_cjk(v,1),0);
        lv_obj_add_event_cb(dd,seg_dd_font_cb,LV_EVENT_READY,v);
        lv_dropdown_set_symbol(dd,NULL);   /* CJK 字体无箭头字形:隐藏防豆腐块 */
        lv_dropdown_set_options(dd,options);
        lv_dropdown_set_selected(dd,(uint32_t)(v->seg_selected[i]<0?0:v->seg_selected[i]));
        listen(dd,v,(unsigned)i,0,0,LV_EVENT_VALUE_CHANGED);
        setup_seg_colors(v,i);
    }else if(!dropdown && v->seg_dropdowns[i]){
        lv_obj_clean(root);v->seg_dropdowns[i]=NULL;
        for(int j=0;j<n;j++){
            lv_obj_t *b=lv_button_create(root);v->seg_buttons[i][j]=b;
            lv_obj_t *txt=lv_label_create(b);
            z3_style_text_font(txt,fc_cjk(v,1),0);
            lv_label_set_text(txt,v->seg_labels[i][j]);
            lv_label_set_long_mode(txt,LV_LABEL_LONG_CLIP);
            lv_obj_center(txt);
            listen(b,v,(unsigned)i,2+j,j,LV_EVENT_CLICKED);
        }
        setup_seg_colors(v,i);
    }
    if(dropdown){
        lv_obj_set_pos(v->seg_dropdowns[i],0,0);
        lv_obj_set_size(v->seg_dropdowns[i],w,h);
        lv_dropdown_set_selected(v->seg_dropdowns[i],(uint32_t)(v->seg_selected[i]<0?0:v->seg_selected[i]));
        return;
    }
    int each=(w-gap*(n-1))/n;
    for(int j=0;j<n;j++){
        lv_obj_t *b=v->seg_buttons[i][j];if(!b)continue;
        lv_obj_set_pos(b,j*(each+gap),0);lv_obj_set_size(b,each,h);
        if(lv_obj_get_child_count(b))lv_obj_center(lv_obj_get_child(b,0));
    }
}
static void layer_click_cb(lv_event_t *e){
    z3_free_card_view_t *v=lv_event_get_user_data(e);
    if(v&&v->on_bg_click)v->on_bg_click(v->bg_user);
}
void z3_free_card_set_bg_click(z3_free_card_view_t *view,
                                z3_free_card_bg_click_fn fn,void *user){
    if(view){view->on_bg_click=fn;view->bg_user=user;}
}
static void make_item(z3_free_card_view_t *v,size_t i){
    const ha_fl_item_t *spec=&v->model.elements[i];
    const z3_free_item_meta_t *m=&v->model.meta[i];
    lv_obj_t *o=NULL,*label=NULL;
    switch(spec->type){
    case HA_FL_POWER:case HA_FL_BUTTON:
        o=lv_button_create(v->layer);
        if(spec->type==HA_FL_POWER){
            lv_obj_t *icon=lv_image_create(o);
            const void *power_icon=vicon(v,"z3_power_text_23");
            if(power_icon)lv_image_set_src(icon,power_icon);
            lv_image_set_inner_align(icon,LV_IMAGE_ALIGN_CONTAIN);
            lv_obj_set_size(icon,22,22);lv_obj_center(icon);
            lv_obj_set_style_image_recolor_opa(icon,LV_OPA_COVER,0);
            lv_obj_set_clickable(icon,false);
        }else{
            label=lv_label_create(o);lv_label_set_text(label,m->text[0]?m->text:m->label);
        }
        if(spec->type==HA_FL_POWER){
            /* HTML .power: 46px 圆形,图标 22px */
            lv_obj_set_style_radius(o,LV_RADIUS_CIRCLE,0);
        }
        if(label)lv_obj_center(label);listen(o,v,(unsigned)i,0,0,LV_EVENT_CLICKED);break;
    case HA_FL_SLIDER:
        /* detail 弹窗同款(z3_cap_numeric_create 架构):独立视觉条在下,
         * 滑条本体 MAIN 透明叠上——不吃任何主题重涂/默认主题干扰 */
        v->slider_tracks[i]=lv_obj_create(v->layer);
        lv_obj_set_style_pad_all(v->slider_tracks[i],0,0);
        lv_obj_set_style_border_width(v->slider_tracks[i],0,0);
        lv_obj_set_style_bg_opa(v->slider_tracks[i],LV_OPA_COVER,0);
        lv_obj_clear_flag(v->slider_tracks[i],
            LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
        o=lv_slider_create(v->layer);
        lv_slider_set_range(o,!strcmp(m->id,"color_temp")?2000:0,
                               !strcmp(m->id,"color_temp")?6500:!strcmp(m->id,"hue")?360:100);
        if(v->model.standard_header && (!strcmp(v->model.domain,"light")||!strcmp(m->id,"fan_percent"))){
            v->slider_captions[i]=lv_label_create(v->layer);
            /* Same keys as the adapter's localize_captions pass, so both paths stay in sync. */
            lv_label_set_text(v->slider_captions[i],!strcmp(m->id,"brightness")?fc_tr(v,"plugin.entity-ui.caption.brightness","亮度"):!strcmp(m->id,"color_temp")?fc_tr(v,"plugin.entity-ui.caption.color_temp","色温"):!strcmp(m->id,"fan_percent")?fc_tr(v,"plugin.entity-ui.caption.fan_speed","风速"):!strcmp(m->id,"saturation")?fc_tr(v,"plugin.entity-ui.caption.saturation","饱和度"):fc_tr(v,"plugin.entity-ui.caption.hue","颜色"));
            v->slider_values[i]=lv_label_create(v->layer);lv_label_set_text(v->slider_values[i],"--");
            z3_style_text_font(v->slider_captions[i],vf(v,11,0),0);
            z3_style_text_font(v->slider_values[i],vf(v,11,0),0);
            lv_obj_set_style_text_align(v->slider_values[i],LV_TEXT_ALIGN_RIGHT,0);
        }
        listen(o,v,(unsigned)i,0,0,LV_EVENT_RELEASED);break;
    case HA_FL_SEGMENTED:
        o=lv_obj_create(v->layer);transparent(o);
        /* 空调卡两列下拉列标题(2026-11-22 用户定案):mode→模式 fan_mode→风速,
         * 挂在下拉正上方一行小字灰;其他域/其他选项行不创建 */
        if(!strcmp(v->model.domain,"climate") &&
           (!strcmp(m->id,"mode")||!strcmp(m->id,"fan_mode"))){
            v->kind_caption[i]=lv_label_create(v->layer);
            lv_label_set_text(v->kind_caption[i],
                !strcmp(m->id,"fan_mode")?fc_tr(v,"plugin.entity-ui.caption.fan_speed","风速"):fc_tr(v,"plugin.entity-ui.caption.mode","模式"));
            z3_style_text_font(v->kind_caption[i],vf(v,11,0),0);
            z3_style_text_color(v->kind_caption[i],lv_color_hex(palette().muted),0);
            lv_label_set_long_mode(v->kind_caption[i],LV_LABEL_LONG_DOT);
            lv_obj_clear_flag(v->kind_caption[i],LV_OBJ_FLAG_CLICKABLE);
            lv_obj_add_flag(v->kind_caption[i],LV_OBJ_FLAG_HIDDEN);
        }
        break;
    case HA_FL_STEPPER:{
        o=lv_obj_create(v->layer);transparent(o);
        lv_obj_t *minus=lv_button_create(o);lv_obj_set_size(minus,44,44);
        lv_obj_align(minus,LV_ALIGN_LEFT_MID,0,0);
        label=lv_label_create(o);lv_label_set_text(label,m->text[0]?m->text:"24°C");
        lv_obj_set_name(label,!strcmp(m->id,"target_low")?"z3_heating_temperature":!strcmp(m->id,"target_high")?"z3_cooling_temperature":"z3_target_temperature");
        lv_obj_center(label);
        lv_obj_t *plus=lv_button_create(o);lv_obj_set_size(plus,44,44);
        lv_obj_align(plus,LV_ALIGN_RIGHT_MID,0,0);
        lv_obj_t *ml=lv_label_create(minus);lv_label_set_text(ml,"-");z3_style_text_font(ml,vf(v,24,0),0);lv_obj_center(ml);
        lv_obj_t *pl=lv_label_create(plus);lv_label_set_text(pl,"+");z3_style_text_font(pl,vf(v,24,0),0);lv_obj_center(pl);
        lv_obj_set_style_pad_all(minus,0,0);lv_obj_set_style_pad_all(plus,0,0);
        if(!strcmp(v->model.domain,"climate")&&!strcmp(m->id,"target")){
            v->current_temperature=lv_label_create(o);
            lv_obj_set_name(v->current_temperature,"current_temperature");
            lv_label_set_text(v->current_temperature,fc_tr(v,"plugin.entity-ui.card.temp_current","当前温度 --"));
            z3_style_text_font(v->current_temperature,vf(v,12,0),0);
            lv_obj_align(v->current_temperature,LV_ALIGN_BOTTOM_MID,0,0);
        }
        listen(minus,v,(unsigned)i,0,-1,LV_EVENT_CLICKED);
        listen(plus,v,(unsigned)i,1,1,LV_EVENT_CLICKED);break;
    }
    case HA_FL_FAN:case HA_FL_ICON:{
        const char *asset=(spec->type==HA_FL_ICON)?v->model.icon:m->label;
        const void *src=v->resolve_asset?v->resolve_asset(v->user,asset):NULL;
        if(!src)src=vicon(v,asset);
        if(spec->type==HA_FL_ICON){
            /* HTML .icon-box: 42px 圆角12 边框1px 图标居中(图标缺失时也保留 box) */
            o=lv_obj_create(v->layer);transparent(o);
            lv_obj_set_style_radius(o,12,0);
            lv_obj_set_style_border_color(o,lv_color_hex(palette().border),0);
            lv_obj_set_style_border_width(o,1,0);
            lv_obj_set_style_bg_opa(o,LV_OPA_TRANSP,0);
            lv_obj_clear_flag(o,LV_OBJ_FLAG_SCROLLABLE);
            if(src){
                lv_obj_t *img=lv_image_create(o);
                lv_image_set_src(img,src);
                lv_obj_set_style_image_recolor(img,lv_color_hex(palette().accent),0);
                lv_obj_set_style_image_recolor_opa(img,LV_OPA_COVER,0);
                lv_obj_center(img);
                /* 主题切换重涂钩子:theme_recolor_node 按 __accent__ 名重设强调色 */
                lv_obj_set_name(img,"ric__accent__");
                v->icon_image=img;
            }
            /* 无图标资源时保持干净的空 icon-box(不显示 asset 文本) */
            label=NULL;break;
        }
        if(src || spec->type==HA_FL_FAN){
            o=lv_image_create(v->layer);
            lv_image_set_src(o,src?src:(const void *)&z3_fan_image);
        }else {o=lv_label_create(v->layer);lv_label_set_text(o,LV_SYMBOL_IMAGE);label=o;}
        break;
    }
    case HA_FL_CURTAIN:{
        o=lv_obj_create(v->layer);transparent(o);
        lv_obj_t *left=lv_obj_create(o),*right=lv_obj_create(o);
        lv_obj_set_style_pad_all(left,0,0);lv_obj_set_style_pad_all(right,0,0);
        lv_obj_set_style_border_width(left,0,0);lv_obj_set_style_border_width(right,0,0);
        lv_obj_set_scrollable(left,false);lv_obj_set_scrollable(right,false);
        z3_theme_palette_t p=palette();
        lv_color_t curtain=lv_color_hex(z3_theme_domain_color(&p,"cover"));
        lv_obj_set_style_bg_color(left,curtain,0);lv_obj_set_style_bg_color(right,curtain,0);
        lv_obj_set_style_radius(left,2,0);lv_obj_set_style_radius(right,2,0);
        v->visual_value[i]=0;break;
    }
    default:
        o=lv_label_create(v->layer);label=o;
        lv_label_set_text(o,m->text[0]?m->text:
            (spec->type==HA_FL_TITLE?v->model.name:
             spec->type==HA_FL_STATUS?fc_tr(v,"plugin.entity-ui.card.not_connected","未连接"):m->label[0]?m->label:"--"));
        /* 副标题与主标题一起创建(2026-11-24 用户定案):原来在 set_text 首次
         * 带 \n 时惰性建——晚于 mount 的 recolor,灰底色残留且自定义 sub_color
         * 永远等不到重涂。颜色统一交给 recolor,这里不写色。 */
        if(spec->type==HA_FL_TITLE && !v->subtitle_label){
            v->subtitle_label=lv_label_create(v->layer);
            /* 字体固定 12px(2026-11-22 用户定案:比主标题小一号;
             * 首版曾误传 label 对象当字体指针→SIGSEGV,勿回退) */
            z3_style_text_font(v->subtitle_label,vf(v,12,0),0);
            lv_label_set_long_mode(v->subtitle_label,LV_LABEL_LONG_DOT);
        }
        break;
    }
    if(!o)return;
    if(label)z3_style_text_font(label,fc_cjk(v,spec->type!=HA_FL_TITLE),0);
    lv_obj_set_name(o,m->id);
    if(spec->type==HA_FL_TITLE&&v->subtitle_label)
        lv_obj_set_name(v->subtitle_label,"z3_card_subtitle");
    if(spec->type!=HA_FL_BUTTON&&spec->type!=HA_FL_POWER &&
       spec->type!=HA_FL_SLIDER&&spec->type!=HA_FL_STEPPER)transparent(o);
    v->objects[i]=o;v->texts[i]=label;
    const char *alignment=m->align[0] && strcmp(m->align,"inherit")?m->align:v->model.align;
    if(label)label_style(label,alignment);
    if(label&&label==o)lv_label_set_long_mode(label,m->label_lines==2?LV_LABEL_LONG_WRAP:LV_LABEL_LONG_CLIP);
    if(spec->type==HA_FL_SEGMENTED && m->option_count){
        const char *items[Z3_SEG_MAX];
        for(int j=0;j<m->option_count;j++)items[j]=m->options[j];
        set_options_i(v,i,items,m->option_count,m->selected);
    }else if(spec->type==HA_FL_SEGMENTED){set_options_i(v,i,NULL,0,-1);}
}
static void slider_track_theme(z3_free_card_view_t *v,size_t i,const z3_theme_palette_t *p){
    lv_obj_t *track=v->slider_tracks[i];if(!track)return;
    const char *id=v->model.meta[i].id;
    const uint32_t gold[]={0x9B6C2D,0xEAB960,0xFFEDAE};
    const uint32_t kelvin[]={0xFFAD47,0xFFECAF,0xC7E9FF,0x599AFF};
    const uint32_t hue[]={0xEF6566,0xF2DE69,0x7BCC85,0x60C7D8,0xB16AEE,0xEF6566};
    const uint32_t *colors=NULL;unsigned count=0;
    if(!strcmp(v->model.domain,"light")){
        if(!strcmp(id,"brightness")){colors=gold;count=3;}
        else if(!strcmp(id,"color_temp")){colors=kelvin;count=4;}
        else if(!strcmp(id,"hue")){colors=hue;count=6;}
    }
    entity_slider_style(v->objects[i],lv_color_hex(z3_theme_domain_color(p,v->model.domain)),colors!=NULL);
    lv_obj_set_style_bg_color(track,lv_color_hex(p->switch_off),0);
    lv_obj_set_style_radius(track,LV_RADIUS_CIRCLE,0);
    lv_obj_set_style_bg_grad_dir(track,LV_GRAD_DIR_NONE,0);
    lv_obj_set_style_clip_corner(track,true,0);
    if(colors)for(unsigned j=0;j<count-1;j++){
        lv_obj_t *seg=j<lv_obj_get_child_count(track)?lv_obj_get_child(track,j):lv_obj_create(track);
        transparent(seg);lv_obj_set_style_radius(seg,0,0);
        lv_obj_set_pos(seg,LV_PCT(j*100/(count-1)),0);
        lv_obj_set_size(seg,LV_PCT((100+count-2)/(count-1)),LV_PCT(100));
        lv_obj_set_style_bg_opa(seg,LV_OPA_COVER,0);
        lv_obj_set_style_bg_color(seg,lv_color_hex(colors[j]),0);
        lv_obj_set_style_bg_grad_color(seg,lv_color_hex(colors[j+1]),0);
        lv_obj_set_style_bg_grad_dir(seg,LV_GRAD_DIR_HOR,0);
        lv_obj_set_clickable(seg,false);
    }
}
/* 卡片自定义背景图(2026-11-22):bg_image=设备文件路径,最底层整卡铺满,
 * 自然色不参与主题重涂;path 空则隐藏 */
/* 背景图圆角:卡片外圆角 R、边框 bw,图片在边框内侧,应按 R-bw 裁剪才与
 * 可见圆角同心;同时父卡片开 clip_corner 兜底,任何情况下都不让图片画出
 * 卡片圆角之外(2026-11-23 用户:圆角外仍露图片)。 */
static lv_coord_t bg_image_radius(z3_free_card_view_t *v){
    lv_coord_t r=lv_obj_get_style_radius(v->root,0);
    lv_coord_t bw=lv_obj_get_style_border_width(v->root,0);
    if(bw>0)r-=bw;
    return r>0?r:0;
}
void z3_free_card_set_bg_image(z3_free_card_view_t *v,const char *path){
    if(!v||!v->root)return;
    /* Same path already applied to a live, visible image: skip the access()
     * probe and the whole re-apply (set_src decodes + invalidates). */
    if(path&&path[0]&&!strcmp(path,v->last_bg_path)&&v->card_bg_image&&
       !lv_obj_has_flag(v->card_bg_image,LV_OBJ_FLAG_HIDDEN))
        return;
    if(path&&path[0]&&access(path,R_OK)!=0){
        /* Missing path: warn once per distinct path, adapters re-push it. */
        if(strcmp(path,v->bg_warned_path)){
            fprintf(stderr,"[cardbg] missing %s\n",path);
            snprintf(v->bg_warned_path,sizeof v->bg_warned_path,"%s",path);
        }
    }
    if(!path||!path[0]){
        if(v->card_bg_image)lv_obj_add_flag(v->card_bg_image,LV_OBJ_FLAG_HIDDEN);
        v->last_bg_path[0]=0;
        return;
    }
    if(!v->card_bg_image){
        v->card_bg_image=lv_image_create(v->root);
        lv_obj_move_to_index(v->card_bg_image,0);   /* 最底层:所有控件之下 */
        lv_obj_set_pos(v->card_bg_image,0,0);
        lv_obj_set_size(v->card_bg_image,lv_pct(100),lv_pct(100));
        lv_image_set_inner_align(v->card_bg_image,LV_IMAGE_ALIGN_COVER);
        lv_obj_clear_flag(v->card_bg_image,LV_OBJ_FLAG_CLICKABLE);
    }
    static char src[192];
    snprintf(src,sizeof src,"A:%s",path);
    lv_image_set_src(v->card_bg_image,src);
    snprintf(v->last_bg_path,sizeof v->last_bg_path,"%s",path);
    /* 背景图必须随卡片圆角裁剪(2026-11-23 用户:背景超出圆角区)——LVGL 不因
     * 宿主有 radius 就裁子对象;图片自身 radius 走 clip_radius,同时父卡片
     * clip_corner 兜底,两者都按"外圆角-边框"同心裁剪。 */
    lv_obj_set_style_radius(v->card_bg_image,bg_image_radius(v),0);
    lv_obj_set_style_clip_corner(v->card_bg_image,true,0);
    lv_obj_remove_flag(v->card_bg_image,LV_OBJ_FLAG_HIDDEN);
}
static void apply_custom_text_colors(z3_free_card_view_t *v);
static int fc_hex7(const char *s,uint32_t *out);
static void recolor(z3_free_card_view_t *v){
    z3_theme_palette_t p=palette();
    /* 卡片底色 + 不透明度(2026-11-24):原来实体卡底色恒为 p.card,设计器的
     * 「开启态/关闭态背景」从未生效。语义与 Web 预览一致:关闭态有 bg_off 用
     * bg_off,否则回落 bg;两者都空=主题卡色。bg_alpha 0-100 允许半透明,
     * 让整屏壁纸透出。挂 recolor → mount/换主题/开关态切换都同步。 */
    {
        const char *hex=NULL;
        if(!v->model.is_on && v->model.bg_off[0])hex=v->model.bg_off;
        else if(v->model.bg[0])hex=v->model.bg;
        uint32_t bv=0;
        int a=v->model.bg_alpha<0?100:v->model.bg_alpha;
        if(a<0)a=0;else if(a>100)a=100;
        if(hex && fc_hex7(hex,&bv)){
            lv_obj_set_style_bg_color(v->root,lv_color_hex(bv),0);
            lv_obj_set_style_bg_opa(v->root,(lv_opa_t)(a*255/100),0);
            /* 打标记:主题重涂(recolor_all→theme_recolor_node)按 from→to 规则
             * 会把自定义底色改回主题卡色,见到该名跳过 bg 替换 */
            const char *nm=lv_obj_get_name(v->root);
            if(!nm||!strstr(nm,"custombg"))lv_obj_set_name(v->root,"z3_card_custombg");
        }else{
            lv_obj_set_style_bg_color(v->root,lv_color_hex(p.card),0);
            lv_obj_set_style_bg_opa(v->root,(lv_opa_t)(a*255/100),0);
            const char *nm=lv_obj_get_name(v->root);
            if(nm&&strstr(nm,"custombg"))lv_obj_set_name(v->root,"z3_card");
        }
        lv_obj_set_style_border_width(v->root,a==0?0:1,0);
    }
    if(v->card_bg_image)lv_obj_set_style_radius(v->card_bg_image,bg_image_radius(v),0);   /* 换主题卡半径可能变,背景图随裁 */
    if(v->current_temperature)z3_style_text_color(v->current_temperature,lv_color_hex(p.muted),0);
    /* Subtitle is a separate label, not part of objects[]: repaint it explicitly. */
    if(v->subtitle_label)z3_style_text_color(v->subtitle_label,lv_color_hex(p.muted),0);
    lv_color_t fg=lv_color_hex(p.ink),accent=lv_color_hex(z3_theme_domain_color(&p,v->model.domain));
    for(size_t i=0;i<v->model.count;i++){
        lv_obj_t *o=v->objects[i];if(!o)continue;
        ha_fl_type_t kind=v->model.elements[i].type;
        if(v->slider_captions[i])z3_style_text_color(v->slider_captions[i],lv_color_hex(p.muted),0);
        if(v->slider_values[i])z3_style_text_color(v->slider_values[i],lv_color_hex(p.ink),0);
        if(v->kind_caption[i])z3_style_text_color(v->kind_caption[i],lv_color_hex(p.muted),0);
        if(kind==HA_FL_POWER||kind==HA_FL_BUTTON){
            lv_obj_set_style_bg_color(o,kind==HA_FL_BUTTON || !v->model.is_on?
                lv_color_hex(p.card_alt):accent,0);
            /* HTML .power 圆形;BUTTON(文字钮)保持控制圆角 */
            lv_obj_set_style_radius(o,kind==HA_FL_POWER?LV_RADIUS_CIRCLE:p.control_radius,0);
            z3_style_text_color(o,lv_color_hex(kind==HA_FL_BUTTON?p.ink:
                v->model.is_on?p.accent_fg:p.muted),0);
            if(kind==HA_FL_POWER && lv_obj_get_child_count(o)){
                lv_obj_t *image=lv_obj_get_child(o,0);
                lv_obj_set_style_image_recolor(image,lv_color_hex(v->model.is_on?p.accent_fg:p.muted),0);
                lv_obj_set_style_image_recolor_opa(image,LV_OPA_COVER,0);
            }
        }else if(kind==HA_FL_STEPPER){
            for(unsigned child=0;child<lv_obj_get_child_count(o);child++){
                lv_obj_t *b=lv_obj_get_child(o,child);
                if(lv_obj_check_type(b,&lv_button_class)){
                    lv_obj_set_style_bg_color(b,lv_color_hex(p.control_bg),0);
                    lv_obj_set_style_border_color(b,lv_color_hex(p.border),0);
                    lv_obj_set_style_border_width(b,1,0);
                    lv_obj_set_style_radius(b,p.control_radius,0);
                    z3_style_text_color(b,lv_color_hex(p.control_fg),0);
                }
            }
        }else if(kind==HA_FL_SLIDER){
            lv_obj_set_style_bg_opa(o,LV_OPA_TRANSP,LV_PART_MAIN);
            lv_obj_remove_theme(o,LV_PART_MAIN|LV_STATE_DISABLED);
            lv_obj_remove_theme(o,LV_PART_INDICATOR|LV_STATE_DISABLED);
            lv_obj_remove_theme(o,LV_PART_KNOB|LV_STATE_DISABLED);
            slider_track_theme(v,i,&p);
            lv_obj_set_style_bg_opa(o,v->value_missing[i]?LV_OPA_TRANSP:LV_OPA_COVER,LV_PART_KNOB);
            lv_obj_set_style_bg_opa(o,(!v->available||v->value_missing[i])?LV_OPA_TRANSP:LV_OPA_COVER,LV_PART_KNOB|LV_STATE_DISABLED);
            lv_obj_set_style_border_opa(o,v->available&&!v->value_missing[i]?LV_OPA_COVER:LV_OPA_TRANSP,LV_PART_KNOB);
            lv_obj_set_style_border_opa(o,v->available&&!v->value_missing[i]?LV_OPA_COVER:LV_OPA_TRANSP,LV_PART_KNOB|LV_STATE_DISABLED);
        }else if(kind==HA_FL_ICON){
            /* 卡片图标自定义色(2026-11-24 icon_color):图标与图标盒底色同源
             * (盒底=该色 6% 透明);未设则沿用领域强调色 */
            uint32_t iv=0;
            lv_color_t ic=fc_hex7(v->model.icon_color,&iv)?lv_color_hex(iv):accent;
            lv_obj_set_style_bg_color(o,ic,0);lv_obj_set_style_bg_opa(o,16,0);
            lv_obj_set_style_border_color(o,lv_color_hex(p.border),0);
            if(lv_obj_get_child_count(o)){
                lv_obj_t *image=lv_obj_get_child(o,0);
                lv_obj_set_style_image_recolor(image,ic,0);
                lv_obj_set_style_image_recolor_opa(image,LV_OPA_COVER,0);
                /* ★图标名带 __accent__ 会被主题重涂钩子(theme_recolor_node)
                 * 强制改回 palette accent——自定义色必须摘掉该标记,否则
                 * 盒底变自定义色而图标仍是主题色(2026-11-24 实测)。 */
                if(lv_obj_check_type(image,&lv_image_class)){
                    const char *nm=lv_obj_get_name(image);
                    if(iv && nm && strstr(nm,"__accent__"))
                        lv_obj_set_name(image,"z3_card_icon_custom");
                    else if(!iv && nm && strstr(nm,"z3_card_icon_custom"))
                        lv_obj_set_name(image,"ric__accent__");
                }
            }
        }else if(kind==HA_FL_SEGMENTED){setup_seg_colors(v,i);}
        else z3_style_text_color(o,kind==HA_FL_STATUS?lv_color_hex(p.muted):fg,0);
        if(v->texts[i])z3_style_text_color(v->texts[i],
            kind==HA_FL_BUTTON?fg:kind==HA_FL_POWER?lv_color_hex(v->model.is_on?p.accent_fg:p.muted):
            kind==HA_FL_STATUS?lv_color_hex(p.muted):fg,0);
        if(kind==HA_FL_CURTAIN && lv_obj_get_child_count(o)>=2){
            lv_color_t cc=lv_color_hex(z3_theme_domain_color(&p,"cover"));
            lv_obj_set_style_bg_color(lv_obj_get_child(o,0),cc,0);
            lv_obj_set_style_bg_color(lv_obj_get_child(o,1),cc,0);
        }
    }
    apply_custom_text_colors(v);
}
/* 卡片自定义文字颜色(2026-11-24):name_color=标题/sub_color=副标题与状态行
 * /ctrl_color=控制区文字。严格 #rrggbb,空/非法回退主题色;挂在 recolor 末尾,
 * 换主题重涂后自定义色仍保持。 */
static int fc_hex7(const char *s,uint32_t *out){
    if(!s||s[0]!='#')return 0;
    uint32_t v=0;
    for(int i=1;i<7;i++){
        char c=s[i];int d;
        if(c>='0'&&c<='9')d=c-'0';else if(c>='a'&&c<='f')d=c-'a'+10;
        else if(c>='A'&&c<='F')d=c-'A'+10;else return 0;
        v=(v<<4)|(unsigned)d;
    }
    *out=v;return 1;
}
static void apply_custom_text_colors(z3_free_card_view_t *v){
    /* ★三色各用独立值:曾共用一个 cv,后一个 fc_hex7 覆盖后 c_sub 实际拿到
     * ctrl 色——副标题色"永远不生效"的真凶(2026-11-24) */
    uint32_t vn=0,vs=0,vc=0;
    int has_name=fc_hex7(v->model.name_color,&vn);
    int has_sub=fc_hex7(v->model.sub_color,&vs);
    int has_ctrl=fc_hex7(v->model.ctrl_color,&vc);
    if(!has_name&&!has_sub&&!has_ctrl)return;
    lv_color_t c_name=lv_color_hex(has_name?vn:0),c_sub=lv_color_hex(has_sub?vs:0),
               c_ctrl=lv_color_hex(has_ctrl?vc:0);
    if(has_sub){
        if(v->subtitle_label)z3_style_text_color(v->subtitle_label,c_sub,0);
        if(v->current_temperature)z3_style_text_color(v->current_temperature,c_sub,0);
    }
    for(size_t i=0;i<v->model.count;i++){
        ha_fl_type_t kind=v->model.elements[i].type;
        if(has_name&&v->texts[i]&&kind==HA_FL_TITLE)
            z3_style_text_color(v->texts[i],c_name,0);
        if(has_sub){
            if(v->slider_captions[i])z3_style_text_color(v->slider_captions[i],c_sub,0);
            if(v->kind_caption[i])z3_style_text_color(v->kind_caption[i],c_sub,0);
            if(v->texts[i]&&kind==HA_FL_STATUS)z3_style_text_color(v->texts[i],c_sub,0);
        }
        if(has_ctrl){
            if(v->slider_values[i])z3_style_text_color(v->slider_values[i],c_ctrl,0);
            if(kind==HA_FL_BUTTON){
                if(v->objects[i])z3_style_text_color(v->objects[i],c_ctrl,0);
                if(v->texts[i])z3_style_text_color(v->texts[i],c_ctrl,0);
            }else if(kind==HA_FL_STEPPER&&v->objects[i]){
                for(unsigned ch=0;ch<lv_obj_get_child_count(v->objects[i]);ch++){
                    lv_obj_t *b=lv_obj_get_child(v->objects[i],ch);
                    if(lv_obj_check_type(b,&lv_button_class))
                        z3_style_text_color(b,c_ctrl,0);
                }
            }else if(kind==HA_FL_SEGMENTED){
                for(int k=0;k<v->seg_count[i]&&k<Z3_SEG_MAX;k++){
                    lv_obj_t *b=v->seg_buttons[i][k];if(!b)continue;
                    z3_style_text_color(b,c_ctrl,0);
                    if(lv_obj_get_child_count(b))
                        z3_style_text_color(lv_obj_get_child(b,0),c_ctrl,0);
                }
                if(v->seg_dropdowns[i])
                    z3_style_text_color(v->seg_dropdowns[i],c_ctrl,0);
            }else if(v->texts[i]&&kind!=HA_FL_STATUS&&kind!=HA_FL_TITLE)
                z3_style_text_color(v->texts[i],c_ctrl,0);
        }
    }
}
/* Studio / free-card renderer. The default control dock is opt-in because
 * user-authored free layouts may deliberately use different coordinates.
 * Controls always reserve a 44 px touch target and a 12 px bottom inset. */
static int adjustment(ha_fl_type_t type){
    return type==HA_FL_SLIDER||type==HA_FL_SEGMENTED||type==HA_FL_STEPPER||type==HA_FL_BUTTON;
}
static int weather_card(const z3_free_card_view_t *v){
    return v && !strcmp(v->model.domain,"weather");
}
static int powered_off(const z3_free_card_view_t *v){
    static const char *domains[]={"light","fan","climate","switch","input_boolean","humidifier","water_heater","outlet","relay","automation"};
    if(v->model.is_on)return 0;
    for(unsigned i=0;i<sizeof domains/sizeof domains[0];i++)if(!strcmp(v->model.domain,domains[i]))return 1;
    return 0;
}
/* Small (1x1) cards pick the largest value font that still fits the cell. */
static const lv_font_t *fit_value_font(const z3_free_card_view_t *v,const char *text,int width,int tiny,int weather){
    if(!tiny)return weather?vf(v,34,0):vf(v,24,1);
    static const unsigned sizes[]={20,18,16,14,13};
    const char *t=text&&*text?text:"--";
    for(size_t i=0;i<sizeof sizes/sizeof sizes[0];i++){
        const lv_font_t *f=vf(v,sizes[i],1);
        if(!f)continue;
        lv_point_t sz;
        lv_txt_get_size(&sz,t,f,0,0,LV_COORD_MAX,LV_TEXT_FLAG_NONE);
        if(sz.x<=width)return f;
    }
    return vf(v,13,1);
}
static int status_height(const z3_free_card_view_t *v){
    int w=v->root?(int)lv_obj_get_width(v->root):0;
    int h=v->root?(int)lv_obj_get_height(v->root):0;
    int tiny=z3_card_tiny(w,h);
    const lv_font_t *font=vf(v,tiny?12:14,0);   /* 与状态行字号统一 */
    int height=font->line_height;
    int minimum=tiny?16:20;
    return height<minimum?minimum:height;
}
static void z3_free_card_dock(z3_free_card_view_t *v,
                               ha_fl_rect_t *r,int w,int h){
    if(!v->model.dock_controls)return;
    /* 模式 2(关闭禁用):关闭态也按 dock 设计排布控件(底部对齐),
     * 仅置灰禁用;其余模式关闭即隐藏控件,无需 dock。 */
    if(powered_off(v)&&v->inline_style!=2)return;
    int is_climate=!strcmp(v->model.domain,"climate");
    int target=-1,heat=-1,cool=-1,mode=-1,fan=-1;
    int indices[Z3_FREE_MAX_ITEMS],n=0;
    for(size_t i=0;i<v->model.count;i++){
        const ha_fl_type_t type=v->model.elements[i].type;
        const char *id=v->model.meta[i].id;
        if(is_climate){
            if(!strcmp(id,"target") && type==HA_FL_STEPPER)target=(int)i;
            else if(!strcmp(id,"target_low") && type==HA_FL_STEPPER)heat=(int)i;
            else if(!strcmp(id,"target_high") && type==HA_FL_STEPPER)cool=(int)i;
            else if(!strcmp(id,"mode") && type==HA_FL_SEGMENTED)mode=(int)i;
            else if(!strcmp(id,"fan_mode") && type==HA_FL_SEGMENTED)fan=(int)i;
        }
        if(!r[i].visible)continue;
        if(type==HA_FL_BUTTON && !v->model.meta[i].text[0] && !v->model.meta[i].label[0]){r[i].visible=0;continue;}
        if(type!=HA_FL_SLIDER && type!=HA_FL_SEGMENTED &&
           type!=HA_FL_STEPPER && type!=HA_FL_BUTTON)continue;
        if(type==HA_FL_SEGMENTED && v->seg_count[i]==0)continue;
        if(n<Z3_FREE_MAX_ITEMS)indices[n++]=(int)i;
    }
    if(is_climate && target<0 && heat>=0 && cool>=0){
        /* Dual setpoints occupy two independent full-width touch rows. Keep
         * header and existing 3.5.1 spacing; hide rather than overlap. */
        int header=(w<230||h<155?37:65)+status_height(v)+Z3_CARD_DOCK_GAP;
        int bottom=h-Z3_CARD_DOCK_BOTTOM, row=Z3_CARD_DOCK_TOUCH, gap=Z3_CARD_DOCK_GAP;
        int pair=2*row+gap, options=0;
        int show=w>=230&&bottom-header>=pair;
        for(int i=0;i<2;i++){const ha_fl_item_t *e=&v->model.elements[i?cool:heat];if(e->min_width>w-24||e->min_height>row||(e->visible_when==HA_FL_ONLY_ON&&!v->model.is_on)||(e->visible_when==HA_FL_ONLY_OFF&&v->model.is_on))show=0;}
        if(show&&bottom-header>=pair+row+gap+Z3_CARD_DOCK_KIND_H){
            options=(mode>=0&&v->seg_count[mode]>1)||(fan>=0&&v->seg_count[fan]>1);
        }
        if(mode>=0){r[mode].visible=options&&v->seg_count[mode]>1;}
        if(fan>=0){r[fan].visible=options&&v->seg_count[fan]>1;}
        if(options){int both=mode>=0&&r[mode].visible&&fan>=0&&r[fan].visible;
            if(mode>=0&&r[mode].visible){r[mode].x=12;r[mode].y=bottom-row;r[mode].w=both?(w-30)/2:w-24;r[mode].h=row;}
            if(fan>=0&&r[fan].visible){r[fan].x=both?18+(w-30)/2:12;r[fan].y=bottom-row;r[fan].w=both?(w-30)/2:w-24;r[fan].h=row;}
            bottom-=row+gap+Z3_CARD_DOCK_KIND_H;
        }
        r[heat].visible=r[cool].visible=show;
        if(show){r[cool].x=r[heat].x=12;r[cool].w=r[heat].w=w-24;r[cool].h=r[heat].h=row;r[cool].y=bottom-row;r[heat].y=bottom-pair;}
        return;
    }
    if(is_climate && target>=0){
        int tier=w>=390&&h>=200?2:w>=230&&h>=155?1:0;
        z3_card_dock_plan_t plan=z3_card_dock_plan(w,h,tier,1,
             mode>=0&&v->seg_count[mode]>1,fan>=0&&v->seg_count[fan]>1,0);
        if(target>=0){
            r[target].visible=plan.primary;
            if(plan.primary){
                int extra=plan.mode||plan.fan;
                r[target].x=12;r[target].w=w-24;r[target].h=plan.primary_px;
                /* 2026-11-22:选项行上方加列标题(模式/风速),主行再让出 KIND_H */
                r[target].y=h-Z3_CARD_DOCK_BOTTOM-plan.primary_px-
                      (extra?(Z3_CARD_DOCK_TOUCH+Z3_CARD_DOCK_GAP+Z3_CARD_DOCK_KIND_H):0)-
                      (plan.fan_separate?(Z3_CARD_DOCK_TOUCH+Z3_CARD_DOCK_GAP):0);
            }
        }
        if(mode>=0){
            r[mode].visible=plan.mode;
            if(plan.mode){
                r[mode].x=12;r[mode].w=plan.fan?(w-30)/2:w-24;
                r[mode].y=h-Z3_CARD_DOCK_BOTTOM-Z3_CARD_DOCK_TOUCH-
                        (plan.fan_separate?(Z3_CARD_DOCK_TOUCH+Z3_CARD_DOCK_GAP):0);
                r[mode].h=Z3_CARD_DOCK_TOUCH;
            }
        }
        if(fan>=0){
            r[fan].visible=plan.fan;
            if(plan.fan){
                r[fan].x=plan.mode&&!plan.fan_separate?18+(w-30)/2:12;
                r[fan].w=plan.mode&&!plan.fan_separate?(w-30)/2:w-24;
                r[fan].y=h-Z3_CARD_DOCK_BOTTOM-Z3_CARD_DOCK_TOUCH;
                r[fan].h=Z3_CARD_DOCK_TOUCH;
            }
        }
        return;
    }
    /* Other built-in templates: bumping every control to a 44px touch row
     * can make adjacent template rows collide (e.g. curtain slider vs button
     * row), so re-pack the visible controls as touch rows stacked from the
     * footer baseline upward. Rows keep their ORIGINAL template bands (the
     * bump would falsely merge slider and button bands); when the header
     * zone would be invaded, drop the lowest-priority row first (HTML
     * overflow=hide semantics). */
    int orig_y[Z3_FREE_MAX_ITEMS],orig_b[Z3_FREE_MAX_ITEMS];
    for(int j=0;j<n;j++){
        int i=indices[j];
        orig_y[i]=r[i].y;orig_b[i]=r[i].y+r[i].h;
        if(r[i].h<Z3_CARD_DOCK_TOUCH)r[i].h=Z3_CARD_DOCK_TOUCH;
    }
    for(int a=1;a<n;a++){                      /* band order: by original y,x */
        int i=indices[a],b=a-1;
        while(b>=0&&(orig_y[indices[b]]>orig_y[i]||
              (orig_y[indices[b]]==orig_y[i]&&r[indices[b]].x>r[i].x)))
            indices[b+1]=indices[b],b--;
        indices[b+1]=i;
    }
    int row_of[Z3_FREE_MAX_ITEMS],row_prio[Z3_FREE_MAX_ITEMS];
    int nrows=0,row_bottom=-1;
    for(int j=0;j<n;j++){
        int i=indices[j],pr=v->model.elements[i].priority;
        if(!nrows||orig_y[i]>row_bottom){
            row_of[j]=nrows;row_prio[nrows]=pr;
            row_bottom=orig_b[i];nrows++;
        }else{
            row_of[j]=nrows-1;
            if(pr<row_prio[nrows-1])row_prio[nrows-1]=pr;
            if(orig_b[i]>row_bottom)row_bottom=orig_b[i];
        }
    }
    int header_end=v->model.standard_header?((w<230||h<155?37:65)+status_height(v)+Z3_CARD_DOCK_GAP):(h>=200?70:h>=155?58:38);
    int avail=h-Z3_CARD_DOCK_BOTTOM-header_end;
    int total=nrows*Z3_CARD_DOCK_TOUCH+(nrows-1)*Z3_CARD_DOCK_GAP;
    while(total>avail&&(nrows>1||avail<Z3_CARD_DOCK_TOUCH)){
        int worst=0;                            /* drop lowest-priority band */
        for(int q=1;q<nrows;q++)if(row_prio[q]<row_prio[worst])worst=q;
        for(int j=0;j<n;j++)if(row_of[j]==worst)r[indices[j]].visible=0;
        int kept=0;
        for(int q=0;q<nrows;q++){
            if(q==worst)continue;
            for(int j=0;j<n;j++)if(row_of[j]==q)row_of[j]=kept;
            row_prio[kept]=row_prio[q];kept++;
        }
        nrows=kept;
        total=nrows*Z3_CARD_DOCK_TOUCH+(nrows-1)*Z3_CARD_DOCK_GAP;
    }
    if(!nrows)return;
    int ybottom=h-Z3_CARD_DOCK_BOTTOM;
    for(int q=nrows-1;q>=0;q--){
        int ry=ybottom-Z3_CARD_DOCK_TOUCH;
        for(int j=0;j<n;j++)if(row_of[j]==q&&r[indices[j]].visible){
            int i=indices[j];
            r[i].y=ry;r[i].h=Z3_CARD_DOCK_TOUCH;
            /* Docking replaces collision avoidance with authored full-row x. */
            if(v->model.standard_header&&r[i].w>w*4/5){
                int x=(int)(v->model.elements[i].x/v->model.cols*w+0.5f);
                if(x>=0&&x+r[i].w<=w)r[i].x=x;
            }
        }
        ybottom=ry-Z3_CARD_DOCK_GAP;
    }
}
/* 几何幂等设置(2026-11-17 perf):reflow 每卡会被调用两次(mount 末尾 +
 * SIZE_CHANGED),重复 set_pos/set_size 会各自标脏并触发父级布局重算。
 * 值未变则跳过 —— 第二遍基本零成本。 */
static inline void set_pos_if(lv_obj_t *o,int x,int y){
    if(!o)return;
    if(lv_obj_get_x(o)==x&&lv_obj_get_y(o)==y)return;
    lv_obj_set_pos(o,x,y);
}
static inline void set_size_if(lv_obj_t *o,int w,int h){
    if(!o)return;
    if(lv_obj_get_width(o)==w&&lv_obj_get_height(o)==h)return;
    lv_obj_set_size(o,w,h);
}
/* reflow 输入签名:尺寸 + is_on + 每项(类型/最小尺寸/可见条件/几何/分段能力/文字) */
static unsigned long long reflow_sig(z3_free_card_view_t *v,int w,int h){
    unsigned long long s=1469598103934665603ULL;
    #define MIX(x) do{s^=(unsigned long long)(x);s*=1099511628211ULL;}while(0)
    MIX(w);MIX(h);MIX(v->model.is_on);MIX(v->inline_style);
    for(size_t i=0;i<v->model.count;i++){
        const ha_fl_item_t *e=&v->model.elements[i];
        MIX(e->type);MIX(e->min_width);MIX(e->min_height);MIX(e->visible_when);
        MIX(e->w);MIX(e->h);MIX(e->x);MIX(e->y);
        MIX(v->seg_count[i]>0);
        MIX(v->model.meta[i].text[0]!=0);
    }
    #undef MIX
    return s;
}
void z3_free_card_force_reflow(z3_free_card_view_t *v){
    if(!v)return;
    v->resolve_valid=0;      /* 作废上次(可能是启动中间态)的求解缓存 */
    z3_free_card_reflow(v);
}
void z3_free_card_reflow(z3_free_card_view_t *v){
    if(!v||!v->layer)return;
    int w=(int)lv_obj_get_width(v->root),h=(int)lv_obj_get_height(v->root);
    if(w<=0||h<=0)return;
    const int tiny=z3_card_tiny(w,h);
    unsigned long long sig=reflow_sig(v,w,h);
    if(v->resolve_valid&&sig==v->resolve_sig&&w==v->resolve_w&&h==v->resolve_h)return;
    v->resolve_sig=sig;v->resolve_w=w;v->resolve_h=h;v->resolve_valid=1;
    set_size_if(v->layer,w,h);
    if(v->model.standard_header){
        lv_obj_t *surface=lv_obj_find_by_name(v->root,"z3_card_surface");
        if(surface)lv_obj_set_style_radius(surface,w<230||h<155?12:palette().card_radius,0);
    }
    ha_fl_rect_t rects[Z3_FREE_MAX_ITEMS];
    ha_fl_item_t eligible[Z3_FREE_MAX_ITEMS];
    memcpy(eligible,v->model.elements,v->model.count*sizeof eligible[0]);
    for(size_t i=0;i<v->model.count;i++){
        if((eligible[i].type==HA_FL_SEGMENTED && v->seg_count[i]==0)||
           (powered_off(v)&&v->inline_style!=2&&
            (adjustment(eligible[i].type)||eligible[i].type==HA_FL_VALUE||eligible[i].type==HA_FL_FAN))||
           (!strcmp(v->model.meta[i].id,"power_reading")&&!v->model.meta[i].text[0]))
            eligible[i].min_width=100000; /* no capability => no fake control */
    }
    ha_fl_card_t card={v->model.cols,v->model.rows,v->model.is_on,
                       eligible,v->model.count};
    if(ha_fl_resolve(&card,w,h,rects,Z3_FREE_MAX_ITEMS)<0)return;
    z3_free_card_dock(v,rects,w,h);
    if(v->model.standard_header && (!strcmp(v->model.domain,"sensor") || !strcmp(v->model.domain,"binary_sensor") || !strcmp(v->model.domain,"clock") || !strcmp(v->model.domain,"weather"))){
        for(size_t i=0;i<v->model.count;i++)if(v->model.elements[i].type==HA_FL_VALUE){
            if(tiny){
                int vw=w-16;
                const lv_font_t *f=fit_value_font(v,v->model.meta[i].text,vw,1,weather_card(v));
                int vh=f?f->line_height:18; if(vh<18)vh=18;
                rects[i].x=8;rects[i].w=vw;rects[i].h=vh;rects[i].y=h-8-vh;
            }else{
                rects[i].x=17;rects[i].w=w-34;rects[i].h=40;
                rects[i].y=h-12-rects[i].h;
            }
        }
    }
    if(v->model.standard_header)z3_card_header_layout(v->model.elements,v->model.count,rects,w,h);
    if(v->model.standard_header){
        int bottom=tiny?8:Z3_CARD_DOCK_BOTTOM,gap=tiny?4:Z3_CARD_DOCK_GAP;
        int left=tiny?8:(w<230||h<155?8:17),top=h-bottom;
        int controls=0,values=0,has_power=0,sh=status_height(v);
        for(size_t i=0;i<v->model.count;i++){
            if(v->model.elements[i].type==HA_FL_POWER&&rects[i].visible)has_power=1;
            if(rects[i].visible&&adjustment(v->model.elements[i].type)){
                if(rects[i].y<top)top=rects[i].y;controls++;
            }
        }
        /* 空调列标题占位(模式/风速):无主行小卡状态行需再上移,防压字 */
        for(size_t i=0;i<v->model.count;i++)
            if(v->kind_caption[i]&&rects[i].visible&&
               rects[i].y-Z3_CARD_DOCK_KIND_H>=40&&
               rects[i].y-Z3_CARD_DOCK_KIND_H<top)
                top=rects[i].y-Z3_CARD_DOCK_KIND_H;
        if(!controls)for(size_t i=0;i<v->model.count;i++)if(rects[i].visible&&v->model.elements[i].type==HA_FL_VALUE){
            int vh=40;
            if(tiny){
                const lv_font_t *f=fit_value_font(v,v->model.meta[i].text,w-2*left,1,weather_card(v));
                vh=f?f->line_height:18; if(vh<18)vh=18;
            }
            rects[i].x=left;rects[i].w=w-2*left;rects[i].h=vh;rects[i].y=h-bottom-vh;
            top=rects[i].y;values++;
        }
        int sy=top-(controls||values?gap:0)-sh;
        for(size_t i=0;i<v->model.count;i++)if(v->model.elements[i].type==HA_FL_STATUS&&rects[i].visible){
            int sw=w-2*left;
            if(tiny&&has_power){sw=w-2*left-28-5;if(sw<20)sw=20;}
            rects[i].x=left;rects[i].w=sw;rects[i].h=sh;rects[i].y=sy;
        }
        for(size_t i=0;i<v->model.count;i++)if(v->model.elements[i].type==HA_FL_FAN&&rects[i].visible&&rects[i].y+rects[i].h>sy-gap)
            rects[i].visible=0;
        /* Web 设计器小卡顺序：读数在上、状态小字贴底（.wx-sensor-bottom）。
         * 有读数时把状态行压到最底、读数排其上；无读数时状态单独贴底。 */
        if(tiny && !weather_card(v) && strcmp(v->model.domain,"media_player")){
            int vi=-1,si=-1;
            for(size_t i=0;i<v->model.count;i++){
                if(!rects[i].visible)continue;
                if(v->model.elements[i].type==HA_FL_VALUE)vi=(int)i;
                else if(v->model.elements[i].type==HA_FL_STATUS)si=(int)i;
            }
            /* 状态文本为空（如读数与状态重复被清掉）时不占行：读数直接贴底，
             * 与 Web 预览空 span 不渲染的行为一致。 */
            const int status_shown=si>=0&&v->model.meta[si].text[0];
            int vh_floor=18;
            int shv;
            if(status_shown){shv=vf(v,11,0)->line_height;if(shv<14)shv=14;}
            else if(vi>=0){const lv_font_t *f0=fit_value_font(v,v->model.meta[vi].text,w-16,1,0);vh_floor=f0?f0->line_height:18;if(vh_floor<18)vh_floor=18;shv=vh_floor;}
            else{shv=vf(v,12,0)->line_height;if(shv<16)shv=16;}
            int by=h-8;
            if(si>=0&&status_shown){
                int sw=w-16-(has_power?28+5:0);
                rects[si].x=8;rects[si].w=sw>20?sw:20;rects[si].h=shv;rects[si].y=by-shv;
                by=rects[si].y-4;
            }
            if(vi>=0){
                int vw=w-16;
                const lv_font_t *f=fit_value_font(v,v->model.meta[vi].text,vw,1,0);
                int vh=f?f->line_height:vh_floor; if(vh<vh_floor)vh=vh_floor;
                rects[vi].x=8;rects[vi].w=vw;rects[vi].h=vh;rects[vi].y=by-vh;
            }
        }
    }
    /* 媒体卡底部对齐(2026-11-24 用户：音响的状态值没有底部对齐)：
     * 固定两行——状态行恒贴底(与其它卡状态行同一基线)，主值(当前播放内容)固定
     * 占状态上方 40px。★不能用"value 是否有文本"来决定位置：主题切换重建时
     * 文本到达时序不确定，会出现换主题后又不贴底(实测暖/薄荷/深色轮流复现)。 */
    if(v->model.standard_header && !strcmp(v->model.domain,"media_player")){
        int sh=status_height(v), inset=12;
        for(size_t i=0;i<v->model.count;i++){
            ha_fl_type_t ty=v->model.elements[i].type;
            if(ty==HA_FL_VALUE){
                rects[i].h=40;
                rects[i].y=h-inset-sh-8-40;
            }else if(ty==HA_FL_STATUS){
                rects[i].h=sh;
                rects[i].y=h-inset-sh;
            }
        }
    }
    /* 天气卡专属版式:大图标(48/52px)+ 城市与状态叠在图标右侧,温度大字占
     * 底部。标准 header 的 42px icon 与"状态贴温度上方"对天气卡太散。 */
    if(v->model.standard_header && weather_card(v)){
        int small=w<230||h<155;
        int left=tiny?8:(small?8:17),top=tiny?6:(small?7:15);
        int icon=tiny?28:(small?44:52),gap=tiny?6:(small?8:11);
        int text_x=left+icon+gap,text_end=w-(tiny?8:(small?8:16));
        if(text_end<text_x)text_end=text_x;
        for(size_t i=0;i<v->model.count;i++){
            ha_fl_rect_t *r=&rects[i];if(!r->visible)continue;
            if(v->model.elements[i].type==HA_FL_ICON){
                r->x=left;r->y=top;r->w=icon;r->h=icon;
            }else if(v->model.elements[i].type==HA_FL_TITLE){
                r->x=text_x;r->y=top+(tiny?1:0);r->w=text_end-text_x;r->h=tiny?20:25;
            }else if(v->model.elements[i].type==HA_FL_STATUS){
                if(tiny){/* tiny:状态与温度同排（右对齐），排在值之后 */}
                else{r->x=text_x;r->y=top+25;r->w=text_end-text_x;r->h=17;}
            }else if(v->model.elements[i].type==HA_FL_VALUE){
                if(tiny){
                    const lv_font_t *f=fit_value_font(v,v->model.meta[i].text,w-2*left,1,1);
                    int vh=f?f->line_height:18; if(vh<18)vh=18;
                    r->x=left;r->w=w-2*left;r->h=vh;r->y=h-8-vh;
                }else{
                    int vh=vf(v,34,0)->line_height;
                    if(vh<40)vh=40; if(vh>h/2)vh=h/2;
                    int top_lim=top+icon+10,bot_lim=h-10;
                    int y=top_lim;
                    if(bot_lim-top_lim>vh)y=top_lim+(bot_lim-top_lim-vh)/2;
                    r->x=left;r->w=w-2*left;r->h=vh;r->y=y;
                }
            }
        }
        if(tiny){
            int shv=vf(v,11,0)->line_height; if(shv<14)shv=14;
            int vi=-1,si=-1;
            for(size_t i=0;i<v->model.count;i++){
                if(!rects[i].visible)continue;
                if(v->model.elements[i].type==HA_FL_VALUE)vi=(int)i;
                else if(v->model.elements[i].type==HA_FL_STATUS)si=(int)i;
            }
            if(si>=0){
                if(vi>=0){
                    const lv_font_t *f=fit_value_font(v,v->model.meta[vi].text,w-16,1,1);
                    lv_point_t tsz={0,0};
                    if(f)lv_txt_get_size(&tsz,v->model.meta[vi].text[0]?v->model.meta[vi].text:"--",f,0,0,LV_COORD_MAX,LV_TEXT_FLAG_NONE);
                    int sx=8+(int)tsz.x+6;
                    int sw=w-8-sx;
                    if(sw<20){sx=8;sw=w-16;}
                    rects[si].x=sx;rects[si].w=sw;rects[si].h=shv;rects[si].y=h-8-shv;
                }else{
                    rects[si].x=text_x;rects[si].y=top+20;rects[si].w=text_end-text_x;rects[si].h=16;
                }
            }
        }
    }
    if(v->model.standard_header && !strcmp(v->model.domain,"cover")){
        int top=h-Z3_CARD_DOCK_BOTTOM;
        for(size_t i=0;i<v->model.count;i++)if(rects[i].visible &&
            (v->model.elements[i].type==HA_FL_SLIDER || v->model.elements[i].type==HA_FL_BUTTON||v->model.elements[i].type==HA_FL_STATUS) && rects[i].y<top)top=rects[i].y;
        for(size_t i=0;i<v->model.count;i++)if(v->model.elements[i].type==HA_FL_CURTAIN){
            int art_h=top-112,maximum=h>=400?160:66;
            rects[i].visible=art_h>=32;
            rects[i].x=17;rects[i].y=104;rects[i].w=w-34;
            rects[i].h=art_h<maximum?art_h:maximum;
        }
    }
    for(size_t i=0;i<v->model.count;i++){
        lv_obj_t *o=v->objects[i];if(!o)continue;
        int visible=rects[i].visible;
        if(v->model.elements[i].type==HA_FL_SEGMENTED &&
           v->seg_count[i]>0 && rects[i].w<60)visible=0; /* <60px cannot host dropdown */
        /* 离线/未知实体无文字的按钮(风扇摆头等能力位)不渲染空钮行 */
        if(visible && v->model.elements[i].type==HA_FL_BUTTON &&
           !v->model.meta[i].text[0] && !v->model.meta[i].label[0])visible=0;
        v->visible[i]=visible;
        /* 内联样式 2:关闭时控件不隐藏,置灰禁用(降透明+不可点击) */
        if(visible && (v->model.elements[i].type==HA_FL_POWER||adjustment(v->model.elements[i].type))){
            int dis=powered_off(v)&&v->inline_style==2;
            if(dis){
                lv_obj_add_state(o,LV_STATE_DISABLED);
                lv_obj_clear_flag(o,LV_OBJ_FLAG_CLICKABLE);
                /* 整对象透明:滑条的 INDICATOR/KNOB、按钮图标等一并变淡 */
                lv_obj_set_style_opa(o,110,0);
                if(v->slider_tracks[i])lv_obj_set_style_opa(v->slider_tracks[i],110,0);
            }else{
                lv_obj_remove_state(o,LV_STATE_DISABLED);
                if(v->model.elements[i].type==HA_FL_POWER||v->model.elements[i].type==HA_FL_BUTTON)
                    lv_obj_add_flag(o,LV_OBJ_FLAG_CLICKABLE);
                lv_obj_set_style_opa(o,LV_OPA_COVER,0);
                if(v->slider_tracks[i])lv_obj_set_style_opa(v->slider_tracks[i],LV_OPA_COVER,0);
            }
        }
        if(v->slider_captions[i])lv_obj_set_hidden(v->slider_captions[i],!visible);
        if(v->slider_values[i])lv_obj_set_hidden(v->slider_values[i],!visible);
        /* 空调列标题:挂在下拉正上方一行小字(模式/风速,2026-11-22 用户定案) */
        if(v->kind_caption[i])lv_obj_set_hidden(v->kind_caption[i],!visible);
        if(visible && v->kind_caption[i] && rects[i].y-Z3_CARD_DOCK_KIND_H>=40){
            set_pos_if(v->kind_caption[i],rects[i].x,rects[i].y-Z3_CARD_DOCK_KIND_H);
            set_size_if(v->kind_caption[i],rects[i].w,Z3_CARD_DOCK_KIND_H);
        }
        if(visible && v->slider_captions[i]){
            int x=rects[i].x,y=rects[i].y,width=rects[i].w;
            set_pos_if(v->slider_captions[i],x,y+(rects[i].h-16)/2);
            set_size_if(v->slider_captions[i],30,16);
            set_pos_if(v->slider_values[i],x+width-43,y+(rects[i].h-16)/2);
            set_size_if(v->slider_values[i],43,16);
            rects[i].x+=37;rects[i].w-=87;
        }
        if(!visible){
            lv_obj_set_hidden(o,true);stop_visual(v,i);
            if(v->model.elements[i].type==HA_FL_SLIDER && v->slider_tracks[i])
                lv_obj_set_hidden(v->slider_tracks[i],true);
            continue;
        }
        if(v->model.elements[i].type==HA_FL_SLIDER && v->slider_tracks[i]){
            lv_obj_t *tr=v->slider_tracks[i];
            lv_obj_set_hidden(tr,false);
            set_pos_if(tr,rects[i].x,rects[i].y+(rects[i].h-16)/2);
            set_size_if(tr,rects[i].w,16);
        }
        lv_obj_set_hidden(o,false);
        set_pos_if(o,rects[i].x,rects[i].y);
        set_size_if(o,rects[i].w,rects[i].h);
        ha_fl_type_t it=v->model.elements[i].type;
        if(it==HA_FL_POWER){
            /* HTML .power: 固定 46px 圆形,网格尺寸不覆盖 */
            if(!v->model.standard_header){
                int size=rects[i].w<rects[i].h?rects[i].w:rects[i].h;
                if(size>46)size=46;set_size_if(o,size,size);
            }
            lv_obj_set_style_radius(o,LV_RADIUS_CIRCLE,0);
        }else if(it==HA_FL_SLIDER){
            entity_slider_geometry(o,rects[i].h);
        }else if(it==HA_FL_ICON){
            /* HTML .icon-box 固定 42px;天气卡单独放大到 52px(图标 36px)以便
             * 一眼看清晴/雨/雪状态。 */
            if(!v->model.standard_header){
                int size=rects[i].w<rects[i].h?rects[i].w:rects[i].h;
                int cap=weather_card(v)?52:42;
                if(size>cap)size=cap;set_size_if(o,size,size);
            }
            lv_obj_set_style_radius(o,tiny?8:(weather_card(v)?16:(w<230||h<155?7:12)),0);
            if(tiny){
                lv_obj_set_style_bg_color(o,lv_color_hex(palette().accent),0);
                lv_obj_set_style_bg_opa(o,23,0);
            }else lv_obj_set_style_bg_opa(o,LV_OPA_TRANSP,0);
        }
        if(v->model.standard_header && it==HA_FL_TITLE){
            z3_style_text_font(o,tiny?vf(v,13,1):vf(v,18,0),0);
            lv_label_set_long_mode(o,LV_LABEL_LONG_MODE_DOTS);
            fit_title_mode(o);
        }
        /* 状态行统一 px14(2026-11-24 用户：字号/字重不统一)：原来关闭态 16px、
         * 开启态 14px，同屏看着忽大忽小；1x1 小卡降到 px12 并允许省略。 */
        if(v->model.standard_header && it==HA_FL_STATUS){
            int tiny_has_value=0;
            if(tiny)for(size_t k=0;k<v->model.count;k++)
                if(rects[k].visible&&v->model.elements[k].type==HA_FL_VALUE)tiny_has_value=1;
            z3_style_text_font(o,tiny?vf(v,tiny_has_value?11:12,0):vf(v,14,0),0);
            if(tiny){lv_label_set_long_mode(o,LV_LABEL_LONG_MODE_DOTS);fit_title_mode(o);}
            if(!strcmp(v->model.domain,"camera"))lv_obj_set_style_text_align(o,LV_TEXT_ALIGN_LEFT,0);
        }
        if(it==HA_FL_VALUE){
            const lv_font_t *vfnt=tiny?fit_value_font(v,v->model.meta[i].text,rects[i].w,1,weather_card(v))
                                      :(weather_card(v)?vf(v,34,0):vf(v,24,1));
            z3_style_text_font(o,vfnt,0);
            lv_label_set_long_mode(o,tiny?LV_LABEL_LONG_MODE_DOTS:LV_LABEL_LONG_CLIP);
        }
        if(it==HA_FL_STEPPER && v->texts[i]){
            const lv_font_t *target_font=(!strcmp(v->model.meta[i].id,"target_low")||!strcmp(v->model.meta[i].id,"target_high"))?vf(v,18,0):rects[i].h<64?vf(v,24,0):vf(v,34,0);
            z3_style_text_font(v->texts[i],target_font,0);
            lv_obj_set_width(v->texts[i],rects[i].w>96?rects[i].w-96:1);
            lv_obj_set_style_text_align(v->texts[i],LV_TEXT_ALIGN_CENTER,0);
            if(v->current_temperature&& !strcmp(v->model.meta[i].id,"target")){
                int both=rects[i].h>=target_font->line_height+vf(v,12,0)->line_height+4;
                lv_obj_set_hidden(v->current_temperature,!both);
                if(both){
                    lv_obj_align(v->texts[i],LV_ALIGN_TOP_MID,0,0);
                    lv_obj_align(v->current_temperature,LV_ALIGN_BOTTOM_MID,0,0);
                }else lv_obj_center(v->texts[i]);
            }else lv_obj_center(v->texts[i]);
        }
        if(it==HA_FL_POWER && lv_obj_get_child_count(o)){
            lv_obj_t *image=lv_obj_get_child(o,0);int size=22;
            set_size_if(image,size,size);lv_obj_center(image);
        }
        if(it==HA_FL_ICON && lv_obj_get_child_count(o)){
            lv_obj_t *image=lv_obj_get_child(o,0);
            int size=tiny?(weather_card(v)?20:16):(weather_card(v)?36:(w<230||h<155?23:25));
            set_size_if(image,size,size);
            lv_image_set_inner_align(image,LV_IMAGE_ALIGN_CONTAIN);lv_obj_center(image);
        }
        if(v->model.elements[i].type==HA_FL_SEGMENTED)layout_seg(v,i,rects[i].w,rects[i].h);
        if(v->model.elements[i].type==HA_FL_CURTAIN)curtain_pose(o,v->visual_value[i]);
        if(v->model.elements[i].type==HA_FL_FAN)update_visual(v,i,v->visual_value[i],0);
    }
    /* 副标题跟随主标题几何(2026-11-22 修首帧左上角跳动):set_text 创建副标题
     * 时标题可能还在 (0,0) 中间态(挂载/预构建期,隐藏屏未布局),此前只能等
     * 下一次同步纠正——先左上角再跳回。reflow 落位末尾就地纠正,同帧完成。 */
    if(v->subtitle_label){
        lv_obj_set_hidden(v->subtitle_label,tiny);
        for(size_t i=0;i<v->model.count&&!tiny;i++){
            if(strcmp(v->model.meta[i].id,"title"))continue;
            if(v->texts[i]&&rects[i].visible){
                set_pos_if(v->subtitle_label,rects[i].x,rects[i].y+rects[i].h);
                set_size_if(v->subtitle_label,rects[i].w,Z3_CARD_DOCK_KIND_H);
                fit_title_mode(v->subtitle_label);
            }
            break;
        }
    }
}
static void lifecycle(lv_event_t *e){
    z3_free_card_view_t *v=(z3_free_card_view_t*)lv_event_get_user_data(e);
    if(!v)return;
    if(lv_event_get_code(e)==LV_EVENT_SIZE_CHANGED)z3_free_card_reflow(v);
    else if(lv_event_get_code(e)==LV_EVENT_DELETE){
        for(size_t i=0;i<v->model.count;i++)stop_visual(v,i);
        free(v);
    }
}
z3_free_card_view_t *z3_free_card_mount(lv_obj_t *root,const z3_free_card_t *spec,
    z3_free_card_action_fn action,z3_free_card_asset_fn asset,void *user,z3_i18n *i18n,
    struct z3_widget *host){
    if(!root||!spec||spec->count>Z3_FREE_MAX_ITEMS)return NULL;
    unsigned long long mt0=ic_flight_mono_ms();
    z3_free_card_view_t *v=calloc(1,sizeof *v);if(!v)return NULL;
    v->root=root;v->model=*spec;v->active=1;v->available=1;v->i18n=i18n;v->host=host;
    /* 卡片圆角处不允许任何子对象(优先是背景图)画出可见圆角之外 */
    lv_obj_set_style_clip_corner(root,true,0);
    for(size_t i=0;i<v->model.count;i++)v->model.elements[i].id=v->model.meta[i].id;
    v->reduced_motion=palette().reduce_motion!=0;
    static const char *placeholders[]={"z3_card_title","z3_card_status","z3_card_icon","z3_card_icon_box","z3_card_power","z3_card_preview"};
    for(unsigned j=0;j<sizeof placeholders/sizeof placeholders[0];j++){
        lv_obj_t *obj=lv_obj_find_by_name(root,placeholders[j]);
        if(obj)lv_obj_set_hidden(obj,true);
    }
    for(size_t i=0;i<spec->count;i++)v->model.elements[i].id=v->model.meta[i].id;
    v->on_action=action;v->resolve_asset=asset;v->user=user;
    unsigned long long mt1=ic_flight_mono_ms();
    v->layer=lv_obj_create(root);
    lv_obj_set_name(v->layer,"z3_dynamic_runtime_layer");
    lv_obj_set_pos(v->layer,0,0);lv_obj_set_size(v->layer,LV_PCT(100),LV_PCT(100));
    transparent(v->layer);
    /* 可点层:LVGL 命中递归终止于本层,卡片根的 CLICKED 需经本层转发 */
    lv_obj_add_flag(v->layer,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(v->layer,layer_click_cb,LV_EVENT_CLICKED,v);
    unsigned long long mt2=ic_flight_mono_ms();
    for(size_t i=0;i<v->model.count;i++)make_item(v,i);
    unsigned long long mt3=ic_flight_mono_ms();
    recolor(v);
    unsigned long long mt4=ic_flight_mono_ms();
    /* Grid assignment follows mount. Let LVGL settle the entire screen once;
     * the root SIZE_CHANGED callback resolves this card's final geometry before
     * drawing. Forcing layout here repeats a whole-screen pass per card. */
    lv_obj_add_event_cb(root,lifecycle,LV_EVENT_SIZE_CHANGED,v);
    lv_obj_add_event_cb(root,lifecycle,LV_EVENT_DELETE,v);
    /* ★不再在 mount 末尾主动 reflow(2026-11-17 perf):卡片由 grid 分配尺寸后
     * 必触发 SIZE_CHANGED → lifecycle 里 reflow,几何一致省掉一次求解(≈4.5ms/卡)。
     * 若尺寸恰好未变(无 SIZE_CHANGED),下面这行兜底保证首次布局。 */
    if(!v->resolve_valid)z3_free_card_reflow(v);
    unsigned long long mt5=ic_flight_mono_ms();
    if(mt5-mt0>=8)
        ic_flight_event("CARD mount alloc=%llu layer=%llu items=%llu(n=%d) recolor=%llu reflow=%llu",
                        mt1-mt0,mt2-mt1,mt3-mt2,(int)v->model.count,mt4-mt3,mt5-mt4);
    return v;
}
void z3_free_card_refresh_theme(z3_free_card_view_t *v){
    if(!v)return;
    recolor(v);
    z3_free_card_reduce_motion(v,palette().reduce_motion);
}
void z3_free_card_set_active(z3_free_card_view_t *v,int active){
    if(!v)return;
    v->active=!!active;
    for(size_t i=0;i<v->model.count;i++){
        if(!v->active)stop_visual(v,i);
        else if(v->model.elements[i].type==HA_FL_FAN)update_visual(v,i,v->visual_value[i],0);
    }
}
void z3_free_card_set_available(z3_free_card_view_t *v,int available){
    if(!v)return;
    available=!!available;
    if(v->available==available)return;
    v->available=available;
    for(size_t i=0;i<v->model.count;i++){
        lv_obj_t *o=v->objects[i];
        if(o&&lv_obj_is_valid(o)){
            if(lv_obj_check_type(o,&lv_slider_class))
                lv_obj_set_style_bg_opa(o,LV_OPA_TRANSP,LV_PART_KNOB|LV_STATE_DISABLED);
            if(available){lv_obj_remove_state(o,LV_STATE_DISABLED);lv_obj_set_style_opa(o,LV_OPA_COVER,LV_STATE_DISABLED);}
            else{lv_obj_add_state(o,LV_STATE_DISABLED);lv_obj_set_style_opa(o,LV_OPA_50,LV_STATE_DISABLED);}
        }
        for(int b=0;b<v->seg_count[i]&&b<Z3_SEG_MAX;b++){
            lv_obj_t *sb=v->seg_buttons[i][b];
            if(!sb||!lv_obj_is_valid(sb))continue;
            if(available){lv_obj_remove_state(sb,LV_STATE_DISABLED);lv_obj_set_style_opa(sb,LV_OPA_COVER,LV_STATE_DISABLED);}
            else{lv_obj_add_state(sb,LV_STATE_DISABLED);lv_obj_set_style_opa(sb,LV_OPA_50,LV_STATE_DISABLED);}
        }
        lv_obj_t *dd=v->seg_dropdowns[i];
        if(dd&&lv_obj_is_valid(dd)){
            if(available){lv_obj_remove_state(dd,LV_STATE_DISABLED);lv_obj_set_style_opa(dd,LV_OPA_COVER,LV_STATE_DISABLED);}
            else{lv_obj_add_state(dd,LV_STATE_DISABLED);lv_obj_set_style_opa(dd,LV_OPA_50,LV_STATE_DISABLED);}
        }
    }
}
void z3_free_card_reduce_motion(z3_free_card_view_t *v,int reduce){
    if(!v)return;
    v->reduced_motion=!!reduce;
    for(size_t i=0;i<v->model.count;i++)if(v->model.elements[i].type==HA_FL_FAN)
        update_visual(v,i,v->visual_value[i],0);
}
void z3_free_card_set_inline_style(z3_free_card_view_t *v,int style){
    if(!v||v->inline_style==style)return;
    v->inline_style=style;
    v->resolve_valid=0;              /* sig 未含可见性变化细节:强制整段重排 */
    z3_free_card_reflow(v);
}
void z3_free_card_set_power(z3_free_card_view_t *v,int on){
    if(!v)return;
    if(v->model.is_on!=(on!=0)){
        v->model.is_on=on!=0;
        z3_free_card_reflow(v);
        recolor(v);
    }
}
void z3_free_card_set_icon(z3_free_card_view_t *v,const char *asset_key)
{
    if(!v||!asset_key||!asset_key[0])return;
    if(!strcmp(v->model.icon,asset_key))return;
    snprintf(v->model.icon,sizeof v->model.icon,"%s",asset_key);
    if(!v->icon_image||!lv_obj_is_valid(v->icon_image))return;
    const void *src=v->resolve_asset?v->resolve_asset(v->user,asset_key):NULL;
    if(!src)src=vicon(v,asset_key);
    if(src)lv_image_set_src(v->icon_image,src);
}
void z3_free_card_set_text(z3_free_card_view_t *v,const char *id,const char *text){
    if(!v||!id)return;
    /* 空串(null)按"清空"处理(2026-11-24)：原来直接 return 会让 value 保留上一次
     * 的旧文本(如 "--")，媒体卡"有没有主值"判断据此出错 → 状态行贴底失效。 */
    if(!text)text="";
    if(!strcmp(id,"current_temperature") && v->current_temperature){lv_label_set_text(v->current_temperature,text);return;}
    if(!strcmp(id,"title")){
        /* 2026-11-22 用户定案:主标题单行(超出省略号);副标题独立小灰 label。
         * 文本可含 \n:第一行=主标题,第二行=副标题(区域·类型·状态)。 */
        char main_line[96] = {0}, sub_line[160] = {0};
        const char *nl = strchr(text, '\n');
        if (nl) {
            size_t ml = (size_t)(nl - text);
            if (ml >= sizeof main_line) ml = sizeof main_line - 1;
            memcpy(main_line, text, ml);
            snprintf(sub_line, sizeof sub_line, "%s", nl + 1);
        } else
            snprintf(main_line, sizeof main_line, "%s", text);
        for(size_t i=0;i<v->model.count;i++){
            if(strcmp(v->model.meta[i].id,"title"))continue;
            snprintf(v->model.meta[i].text,sizeof v->model.meta[i].text,"%s",main_line);
            if(v->texts[i]){
                lv_label_set_long_mode(v->texts[i], LV_LABEL_LONG_DOT);
                lv_label_set_text(v->texts[i], main_line);
                fit_title_mode(v->texts[i]);
                if(!v->subtitle_label && v->objects[i]){
                    /* 兜底:make_item 已随标题创建(正常不会走到);仍走到时
                     * 创建后立即补自定义色,不留灰底残留 */
                    lv_obj_t *parent = lv_obj_get_parent(v->texts[i]);
                    v->subtitle_label = lv_label_create(parent);
                    lv_obj_set_style_text_color(v->subtitle_label, lv_color_hex(palette().muted), 0);
                    /* 字体固定 12px(2026-11-22 用户定案:比主标题小一号;
                     * 首版曾误传 label 对象当字体指针→SIGSEGV,勿回退) */
                    lv_obj_set_style_text_font(v->subtitle_label, vf(v,12,0), 0);
                    lv_label_set_long_mode(v->subtitle_label, LV_LABEL_LONG_DOT);
                    apply_custom_text_colors(v);
                }
                if(v->subtitle_label){
                    /* 紧贴主标题正下方(用户定案):x/y 跟随 title 实际坐标 */
                    lv_obj_t *tl = v->texts[i];
                    /* Layout coordinates can still describe the previous frame.
                     * These pixel styles were assigned by the shared layout solver. */
                    lv_obj_set_pos(v->subtitle_label,
                        lv_obj_get_style_x(tl,0),
                        lv_obj_get_style_y(tl,0)+lv_obj_get_style_height(tl,0));
                    lv_obj_set_width(v->subtitle_label,lv_obj_get_style_width(tl,0));
                    lv_label_set_text(v->subtitle_label, sub_line);
                    fit_title_mode(v->subtitle_label);
                }
            }
            break;
        }
        return; /* The generic setter must not restore the combined two-line title. */
    }
    for(size_t i=0;i<v->model.count;i++){
        if(strcmp(v->model.meta[i].id,id))continue;
        int had=v->model.meta[i].text[0]!=0;
        int changed=strcmp(v->model.meta[i].text,text)!=0;
        snprintf(v->model.meta[i].text,sizeof v->model.meta[i].text,"%s",text);
        /* Same text must not invalidate the label: refresh runs at 5 Hz for
         * every mounted card and an unconditional set re-copied and repainted
         * every label each pass (measured full-scene invalidation on weak
         * panels). */
        if(changed&&v->texts[i])lv_label_set_text(v->texts[i],v->model.meta[i].text);
        /* 空文字按钮离线时被隐藏,能力上线拿到文字后恢复 */
        if(!had&&text[0])z3_free_card_reflow(v);
        /* 1x1 小卡：值字号按文本宽度自适应，且状态空↔非空会改变底部占位，
         * 文本变化需要重新求解几何。 */
        else if(changed && (v->model.elements[i].type==HA_FL_VALUE ||
                            v->model.elements[i].type==HA_FL_STATUS) &&
                z3_card_tiny((int)lv_obj_get_width(v->root),(int)lv_obj_get_height(v->root)))
            z3_free_card_force_reflow(v);
        /* 媒体卡(2026-11-24)：status/value 文本变化必须强制重排——reflow 的
         * sig 不含文本，原来只有"空→非空"才重排，导致换主题重建后状态行停在
         * 标准布局位置(中上部)而不贴底。 */
        else if(changed && !strcmp(v->model.domain,"media_player") &&
                (!strcmp(id,"status")||!strcmp(id,"value")))
            z3_free_card_force_reflow(v);
        return;
    }
}
void z3_free_card_set_value(z3_free_card_view_t *v,const char *id,int value){
    if(!v||!id)return;
    for(size_t i=0;i<v->model.count;i++){
        if(strcmp(v->model.meta[i].id,id))continue;
        if(v->slider_values[i]){
            char text[32];
            if(v->available)
                snprintf(text,sizeof text,!strcmp(id,"color_temp")?"%d K":!strcmp(id,"hue")?"%d°":"%d%%",value);
            else
                snprintf(text,sizeof text,"--");
            lv_label_set_text(v->slider_values[i],text);
        }
        lv_obj_t *obj=v->objects[i];if(!obj)return;
        if(v->model.elements[i].type==HA_FL_SLIDER){
            /* 同值不重复设置(2026-11-17 perf):lv_bar 在 LV_ANIM_OFF 下
             * 无条件 lv_obj_invalidate,周期性相同状态会把滑条区反复重绘。 */
            if(!lv_slider_is_dragged(obj)&&lv_slider_get_value(obj)!=value)
                lv_slider_set_value(obj,value,LV_ANIM_OFF);
        }else if(v->model.elements[i].type==HA_FL_SEGMENTED){
            if(value>=0&&value<v->seg_count[i]&&v->seg_selected[i]!=value){
                v->seg_selected[i]=value;setup_seg_colors(v,i);
            }
        }else if(v->model.elements[i].type==HA_FL_FAN||v->model.elements[i].type==HA_FL_CURTAIN){
            /* Repeated HA state snapshots must not restart an in-flight animation. */
            if(v->visual_value[i]==value)return;
            int previous=v->visual_value[i];v->visual_value[i]=value;
            update_visual(v,i,previous,1);
        }else{
            char buf[32];snprintf(buf,sizeof buf,"%d",value);
            z3_free_card_set_text(v,id,buf);
        }
        return;
    }
}
/* Missing attributes keep absolute controls usable, without inventing a reading. */
void z3_free_card_set_reported_value(z3_free_card_view_t *v,const char *id,int value,int reported){
    if(!v||!id)return;
    z3_free_card_set_value(v,id,value);
    for(size_t i=0;i<v->model.count;i++){
        if(strcmp(v->model.meta[i].id,id))continue;
        v->value_missing[i]=!reported;
        if(!reported&&v->slider_values[i])lv_label_set_text(v->slider_values[i],"--");
        if(v->objects[i]&&v->model.elements[i].type==HA_FL_SLIDER)
            {lv_obj_set_style_bg_opa(v->objects[i],reported?LV_OPA_COVER:LV_OPA_TRANSP,LV_PART_KNOB);
             lv_obj_set_style_bg_opa(v->objects[i],reported&&v->available?LV_OPA_COVER:LV_OPA_TRANSP,LV_PART_KNOB|LV_STATE_DISABLED);
             lv_obj_set_style_border_opa(v->objects[i],reported&&v->available?LV_OPA_COVER:LV_OPA_TRANSP,LV_PART_KNOB);
             lv_obj_set_style_border_opa(v->objects[i],reported&&v->available?LV_OPA_COVER:LV_OPA_TRANSP,LV_PART_KNOB|LV_STATE_DISABLED);}
        return;
    }
}
int z3_free_card_set_options(z3_free_card_view_t *v,const char *id,
                               const char *const *labels,int count,int selected){
    if(!v||!id)return -1;
    for(size_t i=0;i<v->model.count;i++)if(!strcmp(v->model.meta[i].id,id)){
        int rc=set_options_i(v,i,labels,count,selected);
        if(rc>0)z3_free_card_reflow(v);
        return rc<0?-1:0;
    }
    return -1;
}

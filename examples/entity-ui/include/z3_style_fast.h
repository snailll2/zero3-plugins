#ifndef Z3_STYLE_FAST_H
#define Z3_STYLE_FAST_H
#include "lvgl.h"
/* Repeated explicit local fonts emit STYLE_CHANGED and remeasure labels;
 * repeated colors still invalidate drawing. Keep inherited overrides and
 * changed active-state/transition values on LVGL's normal update path. */
static inline void z3_style_text_color(lv_obj_t *obj,lv_color_t value,lv_style_selector_t selector){
 lv_style_value_t old;lv_part_t part=lv_obj_style_get_selector_part(selector);
 if(lv_obj_get_local_style_prop(obj,LV_STYLE_TEXT_COLOR,&old,selector)==LV_STYLE_RES_FOUND&&
    lv_color_eq(old.color,value)&&lv_color_eq(lv_obj_get_style_text_color(obj,part),value))return;
 lv_obj_set_style_text_color(obj,value,selector);
}
/* 背景类样式幂等守卫(2026-11-17 perf):root 屏幕每帧/每次切屏都无条件
 * set 背景色会让整个屏幕失效(实测切屏 px=614400 整屏的元凶)。 */
static inline void z3_style_bg_color(lv_obj_t *obj,lv_color_t value,lv_style_selector_t selector){
 lv_style_value_t old;lv_part_t part=lv_obj_style_get_selector_part(selector);
 if(lv_obj_get_local_style_prop(obj,LV_STYLE_BG_COLOR,&old,selector)==LV_STYLE_RES_FOUND&&
    lv_color_eq(old.color,value)&&lv_color_eq(lv_obj_get_style_bg_color(obj,part),value))return;
 lv_obj_set_style_bg_color(obj,value,selector);
}
static inline void z3_style_bg_opa(lv_obj_t *obj,lv_opa_t value,lv_style_selector_t selector){
 lv_style_value_t old;lv_part_t part=lv_obj_style_get_selector_part(selector);
 if(lv_obj_get_local_style_prop(obj,LV_STYLE_BG_OPA,&old,selector)==LV_STYLE_RES_FOUND&&
    old.num==value&&lv_obj_get_style_bg_opa(obj,part)==value)return;
 lv_obj_set_style_bg_opa(obj,value,selector);
}
static inline void z3_style_bg_image_src(lv_obj_t *obj,const void *value,lv_style_selector_t selector){
 lv_style_value_t old;lv_part_t part=lv_obj_style_get_selector_part(selector);
 if(lv_obj_get_local_style_prop(obj,LV_STYLE_BG_IMAGE_SRC,&old,selector)==LV_STYLE_RES_FOUND&&
    old.ptr==value&&lv_obj_get_style_bg_image_src(obj,part)==value)return;
 lv_obj_set_style_bg_image_src(obj,value,selector);
}
/* ★LVGL9 bg_image_opa 默认 0(透明):只设 bg_image_src 背景图永不绘制,
 * 必须显式 COVER(2026-11-24 整屏背景图/内置壁纸同根因)。 */
static inline void z3_style_bg_image_opa(lv_obj_t *obj,lv_opa_t value,lv_style_selector_t selector){
 lv_style_value_t old;lv_part_t part=lv_obj_style_get_selector_part(selector);
 if(lv_obj_get_local_style_prop(obj,LV_STYLE_BG_IMAGE_OPA,&old,selector)==LV_STYLE_RES_FOUND&&
    old.num==value&&lv_obj_get_style_bg_image_opa(obj,part)==value)return;
 lv_obj_set_style_bg_image_opa(obj,value,selector);
}
static inline void z3_style_image_recolor(lv_obj_t *obj,lv_color_t value,lv_style_selector_t selector){
 lv_style_value_t old;lv_part_t part=lv_obj_style_get_selector_part(selector);
 if(lv_obj_get_local_style_prop(obj,LV_STYLE_IMAGE_RECOLOR,&old,selector)==LV_STYLE_RES_FOUND&&
    lv_color_eq(old.color,value)&&lv_color_eq(lv_obj_get_style_image_recolor(obj,part),value))return;
 lv_obj_set_style_image_recolor(obj,value,selector);
}
static inline void z3_style_text_font(lv_obj_t *obj,const lv_font_t *value,lv_style_selector_t selector){
 lv_style_value_t old;lv_part_t part=lv_obj_style_get_selector_part(selector);
 if(lv_obj_get_local_style_prop(obj,LV_STYLE_TEXT_FONT,&old,selector)==LV_STYLE_RES_FOUND&&
    old.ptr==value&&lv_obj_get_style_text_font(obj,part)==value)return;
 lv_obj_set_style_text_font(obj,value,selector);
}
#endif

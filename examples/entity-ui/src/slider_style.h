#pragma once
#include <lvgl.h>

/* LVGL sizes the knob from the full slider height, including touch padding. */
static inline void entity_slider_geometry(lv_obj_t *slider,int height)
{
    lv_obj_set_style_pad_hor(slider,12,LV_PART_MAIN);
    lv_obj_set_style_pad_ver(slider,height>16?(height-16)/2:0,LV_PART_MAIN);
    lv_obj_set_style_pad_all(slider,(24-height)/2,LV_PART_KNOB);
}

static inline void entity_slider_style(lv_obj_t *slider,lv_color_t accent,bool gradient)
{
    lv_obj_set_style_radius(slider,LV_RADIUS_CIRCLE,LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider,accent,LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(slider,gradient?LV_OPA_TRANSP:LV_OPA_COVER,LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider,lv_color_hex(0xffffff),LV_PART_KNOB);
    lv_obj_set_style_bg_opa(slider,LV_OPA_COVER,LV_PART_KNOB);
    lv_obj_set_style_border_color(slider,lv_color_hex(0x546b84),LV_PART_KNOB);
    lv_obj_set_style_border_width(slider,2,LV_PART_KNOB);
    lv_obj_set_style_radius(slider,LV_RADIUS_CIRCLE,LV_PART_KNOB);
    /* A missing reading hides the resting knob. Show the user's drag immediately. */
    lv_obj_set_style_bg_opa(slider,LV_OPA_COVER,LV_PART_KNOB|LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(slider,LV_OPA_COVER,LV_PART_KNOB|LV_STATE_PRESSED);
    lv_obj_set_style_border_color(slider,accent,LV_PART_KNOB|LV_STATE_PRESSED);
}

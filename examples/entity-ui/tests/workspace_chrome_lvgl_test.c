#include "workspace_chrome_lvgl.h"
#include <assert.h>
#include <stdio.h>
static unsigned flushes;
static void flush(lv_display_t *d,const lv_area_t *a,uint8_t *buf){(void)a;(void)buf;flushes++;lv_display_flush_ready(d);}
static lv_obj_t *obj(lv_obj_t *p,int x,int y,int w,int h,const char *name){lv_obj_t *o=lv_obj_create(p);lv_obj_remove_style_all(o);lv_obj_set_pos(o,x,y);lv_obj_set_size(o,w,h);lv_obj_set_name(o,name);lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);lv_obj_set_style_bg_color(o,lv_color_hex(0x345678),0);return o;}
static void same(lv_obj_t *o,int x,int y,int w,int h){assert(lv_obj_get_x(o)==x&&lv_obj_get_y(o)==y&&lv_obj_get_width(o)==w&&lv_obj_get_height(o)==h);}
int main(void){
 lv_init();lv_display_t *d=lv_display_create(1024,600);assert(d);static uint8_t buf[1024*20*4];lv_display_set_buffers(d,buf,NULL,sizeof buf,LV_DISPLAY_RENDER_MODE_PARTIAL);lv_display_set_flush_cb(d,flush);
 lv_obj_t *root=lv_display_get_screen_active(d);lv_obj_remove_style_all(root);
 lv_obj_t *parent=obj(root,0,0,1024,600,"home_view"),*s=obj(parent,0,0,1024,84,"z3_status_bar"),*n=obj(parent,16,100,80,484,"z3_screen_rail"),*c=obj(parent,112,100,896,484,"z3_cards_area");
 lv_obj_t *clock=lv_label_create(s);lv_label_set_text(clock,"12:00");lv_obj_t *button=lv_button_create(n);lv_obj_t *card=lv_label_create(c);lv_label_set_text(card,"Existing card");
 z3_chrome_view v;assert(!z3_chrome_view_init(&v,s,n,c));assert(!z3_chrome_view_apply(&v,(z3_chrome_flags){true,true}));same(c,112,100,896,484);
 assert(!z3_chrome_view_apply(&v,(z3_chrome_flags){false,true}));assert(lv_obj_is_hidden(s)&&!lv_obj_is_hidden(n));same(c,112,16,896,568);same(n,16,16,80,568);
 assert(!z3_chrome_view_apply(&v,(z3_chrome_flags){true,false}));assert(!lv_obj_is_hidden(s)&&lv_obj_is_hidden(n));same(c,16,100,992,484);
 assert(!z3_chrome_view_apply(&v,(z3_chrome_flags){false,false}));assert(lv_obj_is_hidden(s)&&lv_obj_is_hidden(n));same(c,16,16,992,568);lv_refr_now(d);assert(flushes);
 assert(!z3_chrome_view_apply(&v,(z3_chrome_flags){true,true}));same(s,0,0,1024,84);same(n,16,100,80,484);same(c,112,100,896,484);
 assert(lv_obj_get_parent(clock)==s&&lv_obj_get_parent(button)==n&&lv_obj_get_parent(card)==c);assert(!strcmp(lv_label_get_text(clock),"12:00"));
 lv_obj_set_size(parent,480,480);lv_obj_update_layout(root);assert(z3_chrome_view_apply(&v,(z3_chrome_flags){false,true})==Z3_UNSUPPORTED);assert(!lv_obj_is_hidden(s)&&!lv_obj_is_hidden(n));
 lv_display_delete(d);lv_deinit();puts("PASS real LVGL borrowed Editor-shaped objects: hide, reclaim, restore, draw, keep children, reject changed parent size");return 0;
}

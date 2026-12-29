#include "content_subnav.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct { unsigned calls; char selected[Z3_ID_SIZE]; } fixture;
static void flush(lv_display_t *display,const lv_area_t *area,uint8_t *pixels){(void)area;(void)pixels;lv_display_flush_ready(display);}
static int select_route(void *ctx,const char *id){fixture *f=ctx;if(!id||strlen(id)>=sizeof f->selected)return Z3_INVALID;strcpy(f->selected,id);f->calls++;return Z3_OK;}
int main(void){
 lv_init();lv_display_t *display=lv_display_create(480,480);assert(display);
 static uint8_t buffer[480*16*4];lv_display_set_buffers(display,buffer,NULL,sizeof buffer,LV_DISPLAY_RENDER_MODE_PARTIAL);lv_display_set_flush_cb(display,flush);
 lv_obj_t *screen=lv_display_get_screen_active(display),*content=lv_obj_create(screen);lv_obj_set_size(content,480,432);
 z3_workspace_route routes[3]={0};
 strcpy(routes[0].id,"devices.all");strcpy(routes[0].parent_id,"devices");strcpy(routes[0].title,"全部");routes[0].kind=Z3_ROUTE_FILTER;routes[0].flags=Z3_ROUTE_VISIBLE;
 strcpy(routes[1].id,"devices.lights");strcpy(routes[1].parent_id,"devices");strcpy(routes[1].title,"灯光");routes[1].kind=Z3_ROUTE_FILTER;routes[1].flags=Z3_ROUTE_VISIBLE;
 strcpy(routes[2].id,"devices.climate");strcpy(routes[2].parent_id,"devices");strcpy(routes[2].title,"空调");routes[2].kind=Z3_ROUTE_FILTER;routes[2].flags=Z3_ROUTE_VISIBLE;
 fixture f={0};z3_content_subnav *view=NULL;
 z3_content_subnav_config cfg={routes,3,"devices.all",select_route,&f,LV_FONT_DEFAULT,0x3b82f6,0x26323d,0xe5e7eb,0x64748b,48};
 assert(z3_content_subnav_create(content,&cfg,&view)==Z3_OK&&view);
 lv_obj_t *root=z3_content_subnav_root(view);lv_obj_update_layout(root);assert(root&&lv_obj_get_child_count(root)==3&&lv_obj_get_height(root)==48);
 lv_obj_t *all=lv_obj_find_by_name(root,"devices.all"),*lights=lv_obj_find_by_name(root,"devices.lights");assert(all&&lights);
 assert(lv_color_eq(lv_obj_get_style_bg_color(all,0),lv_color_hex(cfg.accent)));
 assert(!lv_color_eq(lv_obj_get_style_bg_color(lights,0),lv_color_hex(cfg.accent)));
 lv_obj_send_event(lights,LV_EVENT_CLICKED,NULL);assert(f.calls==1&&!strcmp(f.selected,"devices.lights"));
 assert(z3_content_subnav_set_active(view,"devices.lights")==Z3_OK);
 assert(lv_color_eq(lv_obj_get_style_bg_color(lights,0),lv_color_hex(cfg.accent)));
 assert(!lv_color_eq(lv_obj_get_style_bg_color(all,0),lv_color_hex(cfg.accent)));
 assert(z3_content_subnav_set_active(view,"missing.route")==Z3_NOT_FOUND);
 z3_content_subnav_destroy(&view);assert(!view&&lv_obj_get_child_count(content)==0);
 cfg.active_route="missing.route";assert(z3_content_subnav_create(content,&cfg,&view)==Z3_NOT_FOUND&&!view&&lv_obj_get_child_count(content)==0);
 lv_refr_now(display);lv_obj_delete(content);lv_display_delete(display);lv_deinit();
 puts("PASS Content Subnav LVGL: route rendering, selected state, click emits route ID, active update, invalid route rollback and teardown");
 return 0;
}

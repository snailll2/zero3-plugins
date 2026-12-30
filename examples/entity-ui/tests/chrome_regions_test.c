#include "navigation_view.h"
#include "ui_editor_v11_gen.h"
extern const lv_image_dsc_t z3_home_accent_24_data,z3_home_muted_24_data,z3_settings_muted_21_data,z3_grid_muted_21_data;
#include "statusbar_region.h"
#include "z3_theme_palette.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {int watch_count,unwatch_count,opened,plugins,shown;bool offline;z3_i18n *i18n;} fixture;
static void flush(lv_display_t *d,const lv_area_t *a,uint8_t *buf){(void)a;(void)buf;lv_display_flush_ready(d);}
static lv_obj_t *named_label(lv_obj_t *p,const char *name){lv_obj_t *l=lv_label_create(p);lv_obj_set_name(l,name);return l;}
static int snapshot(void *ctx,const char *id,z3_resource *r){fixture *f=ctx;memset(r,0,sizeof *r);if(f->offline&&strcmp(id,"system.clock"))return Z3_OFFLINE;r->quality=Z3_VALID;strcpy(r->type,!strcmp(id,"system.clock")?"clock":"sensor");r->field_count=2;strcpy(r->fields[0].key,"state_text");r->fields[0].value.kind=Z3_V_STRING;strcpy(r->fields[0].value.as.text,!strcmp(id,"system.clock")?"12:34":"23.5");strcpy(r->fields[1].key,!strcmp(id,"system.clock")?"date":"unit");r->fields[1].value.kind=Z3_V_STRING;strcpy(r->fields[1].value.as.text,!strcmp(id,"system.clock")?"2026-12-11":"C");return Z3_OK;}
static int watch(void *ctx,const char *id){fixture *f=ctx;assert(*id);f->watch_count++;return Z3_OK;}
static int unwatch(void *ctx,const char *id){fixture *f=ctx;assert(*id);f->unwatch_count++;return Z3_OK;}
static int select_sensors(void *ctx,char ids[5][Z3_RESOURCE_ID_CAP]){fixture *f=ctx;if(f->offline)return Z3_OFFLINE;strcpy(ids[1],"sensor.humidity");return Z3_OK;}
static int show(void *ctx,const char *id){fixture *f=ctx;assert(!strcmp(id,"room"));f->shown++;return Z3_OK;}
static int locale(void *ctx,const char *id){fixture *f=ctx;return z3_i18n_set_locale(f->i18n,id);}
static void settings(void *ctx){((fixture*)ctx)->opened++;}
static void plugins(void *ctx){((fixture*)ctx)->plugins++;}
int main(void){
 /* The host publishes its image descriptors through these pointers; name the four the navigation uses. */
 z3_home_accent_24=&z3_home_accent_24_data;z3_home_muted_24=&z3_home_muted_24_data;z3_settings_muted_21=&z3_settings_muted_21_data;z3_grid_muted_21=&z3_grid_muted_21_data;
 lv_init();lv_display_t *d=lv_display_create(1024,600);assert(d);static uint8_t buf[1024*16*4];lv_display_set_buffers(d,buf,NULL,sizeof buf,LV_DISPLAY_RENDER_MODE_PARTIAL);lv_display_set_flush_cb(d,flush);
 lv_obj_t *root=lv_display_get_screen_active(d),*bar=lv_obj_create(root),*rail=lv_obj_create(root);lv_obj_set_size(bar,1024,84);lv_obj_set_pos(rail,0,100);lv_obj_set_size(rail,80,484);
 fixture f={0};f.i18n=z3_i18n_create(4,"en-US");assert(f.i18n);static const z3_message zh[]={{"zero3.home.settings","Settings-ZH"}};assert(!z3_i18n_register(f.i18n,"zh-CN",zh,1));
 lv_obj_t *clock=named_label(bar,"clock_time"),*date=named_label(bar,"clock_date"),*outside=named_label(root,"clock_time");lv_label_set_text(outside,"outside");
 lv_obj_t *values[5];for(int i=0;i<5;i++){char n[40];snprintf(n,sizeof n,"status_sensor_chip_%d",i);lv_obj_t *chip=lv_obj_create(bar);lv_obj_set_name(chip,n);snprintf(n,sizeof n,"sensor_%d_name",i);named_label(chip,n);snprintf(n,sizeof n,"sensor_%d_value",i);values[i]=named_label(chip,n);snprintf(n,sizeof n,"sensor_%d_unit",i);named_label(chip,n);}
 lv_obj_t *wifi=named_label(bar,"conn_wifi");lv_subject_t *subject=lv_subject_create(LV_SUBJECT_TYPE_INT);assert(subject);lv_subject_set_int(subject,0);
 z3_statusbar s={.root=bar,.i18n=f.i18n,.binding={.context=&f,.snapshot=snapshot},.context=&f,.watch=watch,.unwatch=unwatch,.select=select_sensors,.subjects={NULL,subject}};
 const char *json="{\"temp_entity\":\"sensor.temp\",\"pm25_en\":false,\"show_date\":false}";yyjson_doc *doc=yyjson_read(json,strlen(json),0);assert(doc);z3_statusbar_reset(&s);z3_statusbar_apply(&s,yyjson_doc_get_root(doc));assert(!strcmp(lv_label_get_text(clock),"12:34"));assert(!strcmp(lv_label_get_text(outside),"outside"));assert(lv_obj_is_hidden(date));assert(f.watch_count==2&&z3_statusbar_sensor_mask(&s)==3);assert(!strcmp(z3_statusbar_sensor_entity(&s,1),"sensor.humidity"));assert(!strcmp(lv_label_get_text(values[0]),"23.5"));assert(!z3_statusbar_connection(&s,1,1));assert(lv_subject_get_int(subject)==1);assert(lv_color_eq(lv_obj_get_style_text_color(wifi,0),lv_color_hex(z3_theme_current()->accent)));
 f.offline=true;assert(z3_statusbar_auto_refresh(&s));assert(!strcmp(lv_label_get_text(values[1]),"--"));assert(z3_statusbar_sensor_mask(&s)==0);assert(f.unwatch_count==1);z3_statusbar_destroy(&s);assert(f.unwatch_count==2&&lv_obj_get_parent(clock)==bar);z3_statusbar_destroy(&s);yyjson_doc_free(doc);
 z3_layout_config_t *cfg=calloc(1,sizeof *cfg);assert(cfg);cfg->screen_count=2;strcpy(cfg->screens[0].id,"home");strcpy(cfg->screens[0].name,"Home");strcpy(cfg->screens[1].id,"room");strcpy(cfg->screens[1].name,"Room");
 /* The original home navigation: screens as stacked tiles above the function entries, only
  * the selected tile carrying a background; the label is the tile's first child. */
 z3_navigation n={.rail=rail,.i18n=f.i18n,.font12=LV_FONT_DEFAULT,.font14=LV_FONT_DEFAULT,.context=&f,.show=show,.set_locale=locale,.open_settings=settings,.open_plugins=plugins};z3_navigation_render(&n,cfg,0);assert(lv_obj_get_child_count(rail)==4);
 lv_obj_t *screens=lv_obj_get_child(rail,0),*settings_tile=lv_obj_find_by_name(rail,"zero3_settings"),*plugins_tile=lv_obj_find_by_name(rail,"zero3_plugins");
 assert(!strcmp(lv_obj_get_name(screens),"zero3_navigation_screens")&&lv_obj_get_child_count(screens)==2&&lv_obj_get_parent(lv_obj_find_by_name(rail,"home"))==screens&&lv_obj_get_parent(lv_obj_find_by_name(rail,"room"))==screens);
 assert(lv_obj_get_child(rail,1)==plugins_tile&&lv_obj_get_child(rail,2)==settings_tile&&lv_obj_get_child(rail,3)==lv_obj_find_by_name(rail,"zero3_language"));
lv_obj_send_event(lv_obj_find_by_name(rail,"room"),LV_EVENT_CLICKED,NULL);lv_obj_send_event(settings_tile,LV_EVENT_CLICKED,NULL);lv_obj_send_event(plugins_tile,LV_EVENT_CLICKED,NULL);assert(f.shown==1&&f.opened==1&&f.plugins==1);lv_obj_t *dd=lv_obj_find_by_name(rail,"zero3_language");lv_dropdown_set_selected(dd,1);lv_obj_send_event(dd,LV_EVENT_VALUE_CHANGED,NULL);z3_navigation_localize(&n);assert(!strcmp(lv_label_get_text(lv_obj_get_child(settings_tile,0)),"Settings-ZH"));assert(!strcmp(lv_label_get_text(lv_obj_get_child(plugins_tile,0)),"插件"));z3_navigation_render(&n,cfg,1);
 {lv_obj_t *home=lv_obj_find_by_name(rail,"home"),*room=lv_obj_find_by_name(rail,"room");assert(lv_color_eq(lv_obj_get_style_bg_color(room,0),lv_color_hex(z3_theme_current()->active_tint))&&lv_obj_get_style_bg_opa(room,0)==LV_OPA_COVER);
  assert(lv_obj_get_style_bg_opa(home,0)==LV_OPA_TRANSP&&lv_obj_get_style_bg_opa(lv_obj_find_by_name(rail,"zero3_settings"),0)==LV_OPA_TRANSP&&lv_obj_get_style_bg_opa(lv_obj_find_by_name(rail,"zero3_plugins"),0)==LV_OPA_TRANSP);
  /* Icon above the name, the pair centred as a group: label first, the host's image second. */
  for(lv_obj_t *tile=home;;){assert(lv_obj_check_type(lv_obj_get_child(tile,0),&lv_label_class)&&lv_obj_check_type(lv_obj_get_child(tile,1),&lv_image_class)&&lv_image_get_src(lv_obj_get_child(tile,1)));if(tile==room)break;tile=room;}
  assert(lv_obj_get_height(lv_obj_get_child(room,1))==26&&lv_obj_get_width(lv_obj_get_child(room,1))==26&&lv_obj_get_y(lv_obj_get_child(room,1))*2+54==lv_obj_get_height(room));
  assert(lv_obj_get_style_radius(room,0)==12);}lv_refr_now(d);z3_navigation_destroy(&n);assert(lv_obj_get_child_count(rail)==0);z3_navigation_destroy(&n);
 /* Actual product built-in Factory uses the original rail, owns its child tree,
  * and stages replacements. The old tree is kept when validation fails. */
 n=(z3_navigation){.rail=rail,.i18n=f.i18n,.font12=LV_FONT_DEFAULT,.font14=LV_FONT_DEFAULT,.context=&f,.show=show,.set_locale=locale,.open_settings=settings,.open_plugins=plugins};
 lv_obj_remove_style_all(rail);lv_obj_set_size(rail,80,484);lv_obj_set_scrollable(rail,false);
 named_label(rail,"placeholder");z3_navigation_view *view=NULL;
 assert(!z3_navigation_view_render(&view,&n,cfg,0));assert(view&&lv_obj_get_child_count(rail)==1);
 lv_obj_t *old_stage=lv_obj_get_child(rail,0);assert(!lv_obj_is_hidden(old_stage));
 lv_obj_t *room=lv_obj_find_by_name(rail,"room");assert(room);lv_obj_send_event(room,LV_EVENT_CLICKED,NULL);assert(f.shown==2);
 assert(z3_navigation_view_render(&view,&n,cfg,2)==Z3_INVALID);assert(lv_obj_get_child(rail,0)==old_stage);
 assert(!z3_navigation_view_render(&view,&n,cfg,1));assert(lv_obj_get_child_count(rail)==1);assert(lv_color_eq(lv_obj_get_style_bg_color(lv_obj_find_by_name(rail,"room"),0),lv_color_hex(z3_theme_current()->active_tint)));
 /* Original geometry on the home rail (80x484): 92 px tiles, the entries stacked above the
  * bottom edge, settings outermost, and the screens scrolling above them. */
 {lv_obj_t *st=lv_obj_find_by_name(rail,"zero3_settings"),*pl=lv_obj_find_by_name(rail,"zero3_plugins"),*sc=lv_obj_find_by_name(rail,"zero3_navigation_screens"),*lang=lv_obj_find_by_name(rail,"zero3_language");
  assert(lv_obj_get_width(st)==76&&lv_obj_get_height(st)==92&&lv_obj_get_x(st)==2&&lv_obj_get_y(st)+92==484-40-6-2&&lv_obj_get_y(pl)+92+6==lv_obj_get_y(st));
  assert(lv_obj_get_y(sc)==0&&lv_obj_get_height(sc)+6+98+98==lv_obj_get_y(lang)&&lv_obj_get_y(lang)+40==482);
  assert(lv_obj_get_y(lv_obj_find_by_name(rail,"home"))==0&&lv_obj_get_y(lv_obj_find_by_name(rail,"room"))==96&&lv_obj_get_height(lv_obj_find_by_name(rail,"room"))==92);
  assert(!strcmp(lv_label_get_text(lv_obj_get_child(lv_obj_find_by_name(rail,"room"),0)),"Room")&&!strncmp(lv_label_get_text(lv_obj_get_child(st,0)),"Setting",7));}
 /* Without the language selector the entries end two pixels above the rail bottom, as on the home rail. */
 n.locale_in_settings=true;assert(!z3_navigation_view_render(&view,&n,cfg,0));assert(lv_obj_get_child_count(lv_obj_get_child(lv_obj_get_child(rail,0),0))==3);
 {lv_obj_t *nav=lv_obj_get_child(lv_obj_get_child(rail,0),0),*st=lv_obj_get_child(nav,2),*sc=lv_obj_get_child(nav,0);assert(lv_obj_get_y(st)+92==482&&lv_obj_get_y(lv_obj_get_child(nav,1))+98==lv_obj_get_y(st)&&lv_obj_get_height(sc)==286);}
 n.locale_in_settings=false;assert(!z3_navigation_view_render(&view,&n,cfg,1));
 lv_obj_set_size(rail,80,568);lv_obj_update_layout(root);lv_obj_t *stage=lv_obj_get_child(rail,0),*content=lv_obj_get_child(stage,0);assert(lv_obj_get_height(content)==568);
 lv_obj_set_hidden(rail,true);assert(!z3_navigation_view_render(&view,&n,cfg,0));assert(lv_obj_is_hidden(rail));lv_obj_set_hidden(rail,false);lv_obj_update_layout(root);assert(lv_obj_get_height(lv_obj_get_child(lv_obj_get_child(rail,0),0))==568);z3_navigation_view_localize(view);lv_refr_now(d);z3_navigation_view_destroy(&view);assert(!view&&lv_obj_get_child_count(rail)==0);z3_navigation_view_destroy(&view);
 puts("PASS built-in Navigation Region Factory: staged replacement, rejected invalid config, original rail resize, callbacks and teardown");free(cfg);lv_subject_delete(subject);z3_i18n_destroy(f.i18n);lv_display_delete(d);lv_deinit();puts("PASS actual LVGL: isolated status scope, clock, explicit/auto sensors, offline clear, watch release, navigation events, locale, selected theme, teardown");return 0;
}

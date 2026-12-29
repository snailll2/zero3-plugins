/* Host LVGL fixture for the M2 status-strip region widgets: register the four
 * factories, mount through the real widget contract with both config shapes
 * the designer emits, drive snapshot/resize/theme/visible, unmount. */
#include "z3/widget_factory.h"
#include <assert.h>
#include <lvgl.h>
#include <stdio.h>
#include <string.h>
size_t z3_statusbar_factory_count(void);
const z3_widget_factory *z3_statusbar_factory_at(size_t ordinal);
static void flush(lv_display_t *d,const lv_area_t *a,uint8_t *buf){(void)a;(void)buf;lv_display_flush_ready(d);}
static int snapshot(void *ctx,const char *id,z3_resource *out){
 (void)ctx;memset(out,0,sizeof *out);
 snprintf(out->id,sizeof out->id,"%s",id);
 snprintf(out->type,sizeof out->type,"%s",
  !strcmp(id,"system.clock")?"clock":!strcmp(id,"system.connections")?"connections":!strcmp(id,"system.text")?"text":"sensor");
 out->quality=Z3_VALID;out->revision=7;
 out->field_count=1;
 snprintf(out->fields[0].key,sizeof out->fields[0].key,"state_text");
 out->fields[0].value.kind=Z3_V_STRING;
 snprintf(out->fields[0].value.as.text,Z3_TEXT_CAP,"%s",
  !strcmp(id,"system.connections")?"{\"wifi\":1,\"zigbee\":0}":"19:08");
 return Z3_OK;
}
static void drive(z3_widget_registry *reg,const char *component,const char *resource,const char *config){
 lv_obj_t *parent=lv_obj_create(lv_screen_active());
 lv_obj_set_size(parent,220,44);
 z3_widget *w=NULL;
 int rc=z3_widget_mount_ex(reg,component,"lvgl9",resource,(z3_binding_api){NULL,snapshot,NULL,NULL},parent,config,config?strlen(config):0,&w);
 assert(rc==Z3_OK);
 z3_rect rect={0,0,220,44};z3_widget_resize(w,&rect);
 z3_widget_refresh(w);
 z3_theme theme={0x10b4,0x2965,0xf7bc,0x2dd4,0x7340};
 z3_widget_set_theme(w,&theme);
 z3_widget_set_visible(w,true);
 z3_widget_set_visible(w,false);
 z3_widget_unmount(w);
 lv_obj_delete(parent);
}
int main(void){
 lv_init();
 lv_display_t *d=lv_display_create(320,240);assert(d);
 static uint8_t buf[320*32*4];
 lv_display_set_buffers(d,buf,NULL,sizeof buf,LV_DISPLAY_RENDER_MODE_PARTIAL);
 lv_display_set_flush_cb(d,flush);
 z3_widget_registry *reg=z3_widgets_create(8);assert(reg);
 const char *ids[]={"statusbar.clock","statusbar.sensor","statusbar.connection","statusbar.text"};
 for(size_t i=0;i<z3_statusbar_factory_count();i++){
  const z3_widget_factory *f=z3_statusbar_factory_at(i);
  assert(f&&!strcmp(f->component_id,ids[i])&&!strcmp(f->renderer_id,"lvgl9"));
  assert(!z3_widgets_register(reg,f));
 }
 drive(reg,"statusbar.clock","system.clock","{\"date\":true}");
 drive(reg,"statusbar.clock","system.clock","{\"schema_version\":1,\"values\":{\"date\":false}}");
 drive(reg,"statusbar.sensor","sensor.temp","{\"name\":\"室内温度\",\"unit\":\"°C\"}");
 drive(reg,"statusbar.sensor","sensor.temp","{\"schema_version\":1,\"values\":{\"name\":\"客厅\"}}");
 drive(reg,"statusbar.connection","system.connections","{\"services\":[\"wifi\",\"zigbee\"],\"labels\":{\"wifi\":\"无线\"}}");
 drive(reg,"statusbar.connection","system.connections",NULL);
 drive(reg,"statusbar.text","system.text","{\"text\":\"欢迎回家\"}");
 drive(reg,"statusbar.text","system.text","{\"schema_version\":1,\"values\":{}}");
 /* A wrong resource type never mounts: the sensor factory rejects a clock. */
 z3_widget *bad=NULL;
 assert(z3_widget_mount_ex(reg,"statusbar.sensor","lvgl9","system.clock",(z3_binding_api){NULL,snapshot,NULL,NULL},lv_screen_active(),NULL,0,&bad)==Z3_UNSUPPORTED);
 z3_widgets_destroy(reg);
 lv_display_delete(d);lv_deinit();
 puts("PASS statusbar region widgets: four factories mount with both config shapes and reject mismatched resources");
 return 0;
}

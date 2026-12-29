#include "statusbar_region.h"
#include "statusbar_config.h"
#include "z3_theme_palette.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
static void label(lv_obj_t *root,const char *name,const char *text){lv_obj_t *l=lv_obj_find_by_name(root,name);if(l&&lv_obj_check_type(l,&lv_label_class))lv_label_set_text(l,text);}
static void localize_header(z3_statusbar *w){
 static const struct {const char *name,*key,*fallback;} t[]={
 {"sensor_2_name","plugin.entity-ui.sensor.pm25","PM2.5"},{"sensor_0_name","plugin.entity-ui.sensor.temp","室内温度"},{"sensor_1_name","plugin.entity-ui.sensor.humidity","室内湿度"},{"sensor_3_name","plugin.entity-ui.sensor.co2","二氧化碳"},{"sensor_4_name","plugin.entity-ui.sensor.hcho","甲醛"},{"conn_ethernet","plugin.entity-ui.conn.ethernet","有线"},{"conn_cloud","plugin.entity-ui.conn.cloud_mijia","米家云"},{"conn_bluetooth","plugin.entity-ui.conn.bluetooth","蓝牙"}};
 for(size_t i=0;i<sizeof t/sizeof *t;i++)label(w->root,t[i].name,z3_tr(w->i18n,t[i].key,t[i].fallback));
}
void z3_statusbar_clock(z3_statusbar *w){if(!w||!w->root||!w->binding.snapshot)return;z3_resource *r=malloc(sizeof *r);if(!r)return;z3_binding_api b=w->binding;int rc=b.snapshot(b.context,"system.clock",r);const z3_value *t=!rc&&r->quality==Z3_VALID?z3_resource_field(r,"state_text"):NULL,*d=!rc&&r->quality==Z3_VALID?z3_resource_field(r,"date"):NULL;label(w->root,"clock_time",t&&t->kind==Z3_V_STRING?t->as.text:"--:--");label(w->root,"clock_date",d&&d->kind==Z3_V_STRING?d->as.text:"--");free(r);}
unsigned z3_statusbar_sensor_mask(const z3_statusbar *w){return w?w->sensor_valid:0;}
const char *z3_statusbar_sensor_entity(const z3_statusbar *w,unsigned slot){return w&&slot<5?w->sensor_ids[slot]:NULL;}
void z3_statusbar_refresh(z3_statusbar *w){
 if(!w||!w->root||!w->binding.snapshot)return;
 w->sensor_valid=0;z3_resource *r=malloc(sizeof *r);if(!r)return;z3_binding_api b=w->binding;
 for(int i=0;i<5;i++){
  int rc=w->sensor_ids[i][0]?b.snapshot(b.context,w->sensor_ids[i],r):Z3_NOT_FOUND;
  const z3_value *v=!rc&&r->quality==Z3_VALID&&!strcmp(r->type,"sensor")?z3_resource_field(r,"state_text"):NULL;
  const z3_value *u=v?z3_resource_field(r,"unit"):NULL;
  char key[32];snprintf(key,sizeof key,"sensor_%d_value",i);lv_obj_t *value=lv_obj_find_by_name(w->root,key);
  if(value&&lv_obj_check_type(value,&lv_label_class)&&v&&v->kind==Z3_V_STRING&&v->as.text[0])w->sensor_valid|=1u<<i;
  label(w->root,key,v&&v->kind==Z3_V_STRING?v->as.text:"--");
  snprintf(key,sizeof key,"sensor_%d_unit",i);label(w->root,key,u&&u->kind==Z3_V_STRING?u->as.text:"");
 }
 free(r);
}
static void clear_watches(z3_statusbar *w){w->sensor_valid=0;for(int i=0;i<5;i++){if(w->unwatch&&w->sensor_ids[i][0])(void)w->unwatch(w->context,w->sensor_ids[i]);w->sensor_ids[i][0]=0;w->sensor_auto[i]=false;}}
bool z3_statusbar_auto_refresh(z3_statusbar *w){
 if(!w||!w->root)return false;
 bool needed=false;for(unsigned i=0;i<5;i++)needed|=w->sensor_auto[i];if(!needed)return false;
 char ids[5][Z3_RESOURCE_ID_CAP]={{0}};int rc=Z3_OFFLINE;
 if(w->select)rc=w->select(w->context,ids);
 bool changed=false;
 if(rc){if(rc!=Z3_OFFLINE)return false;for(unsigned i=0;i<5;i++)if(w->sensor_auto[i]&&w->sensor_ids[i][0]){if(w->unwatch)(void)w->unwatch(w->context,w->sensor_ids[i]);w->sensor_ids[i][0]=0;changed=true;}if(changed)z3_statusbar_refresh(w);
 return changed;}
 for(unsigned i=0;i<5;i++)if(w->sensor_auto[i]&&memchr(ids[i],0,sizeof ids[i])&&strcmp(w->sensor_ids[i],ids[i])){
  if(w->unwatch&&w->sensor_ids[i][0])(void)w->unwatch(w->context,w->sensor_ids[i]);
  w->sensor_ids[i][0]=0;
  if(ids[i][0]&&strlen(ids[i])<sizeof w->sensor_ids[i]&&(!w->watch||!w->watch(w->context,ids[i])))strcpy(w->sensor_ids[i],ids[i]);
  changed=true;
 }
 if(changed)z3_statusbar_refresh(w);
 return changed;
}
void z3_statusbar_apply(z3_statusbar *w,yyjson_val *sb){
 if(!w||!w->root||(sb&&!z3_sb_validate(sb)))return;
 clear_watches(w);localize_header(w);
 const char *names[]={"clock_time","clock_date","flex_conn_home","flex_conn_wifi","flex_conn_bluetooth","flex_conn_cloud","flex_conn_ethernet","flex_conn_zigbee"};
 for(int i=0;i<8;i++){lv_obj_t *o=lv_obj_find_by_name(w->root,names[i]);if(o)lv_obj_set_hidden(o,!z3_sb_on(yyjson_obj_get(sb,z3_sb_flags[i])));}
 
 for(int i=0;i<5;i++){
  char key[40];snprintf(key,sizeof key,"status_sensor_chip_%d",i);lv_obj_t *chip=lv_obj_find_by_name(w->root,key);bool enabled=z3_sb_on(z3_sb_slot(sb,i,"en"));if(chip)lv_obj_set_hidden(chip,!enabled);
  const char *name=yyjson_get_str(z3_sb_slot(sb,i,"name")),*id=yyjson_get_str(z3_sb_slot(sb,i,"entity"));
  int icon=z3_sb_icon(yyjson_get_str(z3_sb_slot(sb,i,"icon")));if(icon<0)icon=i;
  if(chip){lv_obj_t *im=lv_obj_get_child(chip,0);if(im&&w->icons[icon]&&lv_obj_check_type(im,&lv_image_class))lv_image_set_src(im,w->icons[icon]);}
  if(name&&*name){snprintf(key,sizeof key,"sensor_%d_name",i);label(w->root,key,name);}
  snprintf(key,sizeof key,"sensor_%d_value",i);label(w->root,key,"--");
  snprintf(key,sizeof key,"sensor_%d_unit",i);label(w->root,key,"");
  if(enabled&&id&&*id){if(strlen(id)<sizeof w->sensor_ids[i]&&(!w->watch||!w->watch(w->context,id)))strcpy(w->sensor_ids[i],id);}
  else if(enabled)w->sensor_auto[i]=true;
 }
 (void)z3_statusbar_auto_refresh(w);z3_statusbar_refresh(w);
}
void z3_statusbar_reset(z3_statusbar *w){
 if(!w||!w->root)return;
 localize_header(w);
 z3_statusbar_clock(w);for(int i=0;i<5;i++){char key[32];snprintf(key,sizeof key,"sensor_%d_value",i);label(w->root,key,"--");}
 for(size_t i=0;i<6;i++)if(w->subjects[i])lv_subject_set_int(w->subjects[i],0);
}
int z3_statusbar_connection(z3_statusbar *w,int slot,int status){
 if(!w||!w->root||slot<0||slot>=6||status<0||status>3)return Z3_INVALID;

 const char *names[]={"conn_home","conn_wifi","conn_bluetooth","conn_cloud","conn_ethernet","conn_zigbee"};
 if(w->subjects[slot]&&lv_subject_get_int(w->subjects[slot])!=status)lv_subject_set_int(w->subjects[slot],status);
 lv_obj_t *o=lv_obj_find_by_name(w->root,names[slot]);const z3_theme_palette_t *t=z3_theme_current();if(o)lv_obj_set_style_text_color(o,lv_color_hex(status==1?t->accent:status==2?t->warning:status==3?t->error:t->muted),0);return Z3_OK;
}
int z3_statusbar_sensor(z3_statusbar *w,int slot,const char *text){if(!w||!w->root||slot<0||slot>=5||!text||strlen(text)>80)return Z3_INVALID;char name[32];snprintf(name,sizeof name,"sensor_%d_value",slot);label(w->root,name,text);return Z3_OK;}

void z3_statusbar_destroy(z3_statusbar *w){if(!w)return;clear_watches(w);memset(w,0,sizeof *w);}

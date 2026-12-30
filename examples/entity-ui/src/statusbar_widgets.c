/* Compact region widgets for the borrowed status strip (M2). These factories
 * mount only in Z3_WIDGET_REGION_STATUS; geometry comes from the layout doc's
 * region_widgets records in permille of the strip, mapped to pixels by the
 * host. The clock and sensor widgets read their bound resource; the
 * connection and text widgets are driven by the host's synthetic snapshot
 * ("system.connections") and instance config, so no new host ABI is needed. */
#include "z3/widget_factory.h"
#include "entity_i18n.h"
#include <lvgl.h>
#include <yyjson.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Borrowed workspace i18n handle storage (see entity_i18n.h). The workspace
 * publishes it at creation and card mounts republish the same borrowed pointer. */
static z3_i18n *entity_i18n;
z3_i18n *z3_entity_ui_i18n(void){return entity_i18n;}
void z3_entity_ui_i18n_set(z3_i18n *i){entity_i18n=i;}

/* The exact 9.6 target SDK deprecates generic flag mutations. */
static void hide(lv_obj_t *o,int h){
 if(!o)return;
#if LVGL_VERSION_MAJOR == 9 && LVGL_VERSION_MINOR < 6
 if(h)lv_obj_add_flag(o,LV_OBJ_FLAG_HIDDEN);else lv_obj_remove_flag(o,LV_OBJ_FLAG_HIDDEN);
#else
 lv_obj_set_hidden(o,h!=0);
#endif
}
static void no_scroll(lv_obj_t *o){
#if LVGL_VERSION_MAJOR == 9 && LVGL_VERSION_MINOR < 6
 lv_obj_remove_flag(o,LV_OBJ_FLAG_SCROLLABLE);
#else
 lv_obj_set_scrollable(o,false);
#endif
}
static void no_click(lv_obj_t *o){
#if LVGL_VERSION_MAJOR == 9 && LVGL_VERSION_MINOR < 6
 lv_obj_remove_flag(o,LV_OBJ_FLAG_CLICKABLE);
#else
 lv_obj_set_clickable(o,false);
#endif
}
extern lv_font_t *z3_px11 __attribute__((weak));
extern lv_font_t *z3_px12 __attribute__((weak));
extern lv_font_t *z3_px14 __attribute__((weak));
extern lv_font_t *z3_px18 __attribute__((weak));
extern lv_font_t *z3_px24 __attribute__((weak));
static lv_font_t *weak_font(lv_font_t **slot){return slot?*slot:NULL;}
static const lv_font_t *font(z3_widget *host,int size){
 const lv_font_t *f=host?(const lv_font_t *)z3_widget_font(host,Z3_WIDGET_FONT_REGULAR,(unsigned)size):NULL;
 if(f)return f;
#define WEAK_FONT(slot) weak_font(&(slot))
 if(size>=24)f=WEAK_FONT(z3_px24);else if(size>=18)f=WEAK_FONT(z3_px18);else if(size>=14)f=WEAK_FONT(z3_px14);
 else if(size>=12)f=WEAK_FONT(z3_px12);else f=WEAK_FONT(z3_px11);
#undef WEAK_FONT
 return f?f:(const lv_font_t *)&lv_font_montserrat_14;
}
static lv_color_t rgb565(uint16_t n){return lv_color_make((uint8_t)(((n>>11)&31)*255/31),(uint8_t)(((n>>5)&63)*255/63),(uint8_t)((n&31)*255/31));}
static const z3_value *field(const z3_resource *r,const char *key){
 if(!r)return NULL;
 for(size_t i=0;i<r->field_count&&i<Z3_FIELD_MAX;i++)if(!strcmp(key,r->fields[i].key))return &r->fields[i].value;
 return NULL;
}
static const char *text_of(const z3_value *v){return v&&v->kind==Z3_V_STRING?v->as.text:NULL;}
/* Region widgets may receive the plugin_config envelope {schema_version,
 * values} or a plain object; accept both so the host can pass either shape. */
static yyjson_val *config_root(const char *json,size_t len,yyjson_doc **doc){
 if(!json||!len)return NULL;
 *doc=yyjson_read(json,len,0);
 yyjson_val *root=*doc?yyjson_doc_get_root(*doc):NULL;
 if(!yyjson_is_obj(root)){yyjson_doc_free(*doc);*doc=NULL;return NULL;}
 yyjson_val *values=yyjson_obj_get(root,"values");
 return yyjson_is_obj(values)?values:root;
}
static bool value_bool(yyjson_val *o,const char *key,bool fallback){
 yyjson_val *v=o?yyjson_obj_get(o,key):NULL;return yyjson_is_bool(v)?yyjson_get_bool(v):fallback;
}
static void copy_text(yyjson_val *o,const char *key,char *out,size_t cap){
 yyjson_val *v=o?yyjson_obj_get(o,key):NULL;const char *s=yyjson_get_str(v);
 if(s&&strlen(s)<cap)snprintf(out,cap,"%s",s);
}

/* ---- clock ---- */
typedef struct{lv_obj_t *root,*time,*date;lv_color_t fg;int w,h;bool show_date;char time_text[32],date_text[48];z3_widget *host;}clock_view;
static void clock_render(clock_view *v){
 int w=v->w,h=v->h;
 bool small=h<38,show_date=v->show_date&&h>=32;
 int time_h=small?18:24,date_h=show_date?14:0;
 int y=(h-time_h-date_h)/2;
 if(y<0)y=0;
 hide(v->date,!show_date);
 lv_obj_set_style_text_font(v->time,font(v->host,small?16:20),0);
 lv_label_set_text(v->time,*v->time_text?v->time_text:"--:--");
 lv_obj_set_pos(v->time,0,y);lv_obj_set_size(v->time,w,time_h);
 lv_obj_set_style_text_font(v->date,font(v->host,12),0);
 lv_label_set_text(v->date,v->date_text);
 lv_obj_set_pos(v->date,0,y+time_h);lv_obj_set_size(v->date,w,14);
}
static int clock_create(z3_widget *w,void *parent,void **out){
 clock_view *v=calloc(1,sizeof *v);if(!v)return Z3_FAILED;
 v->host=w;v->fg=lv_color_hex(0xe2e8f0);v->show_date=true;v->w=120;v->h=40;
 const char *json=NULL;size_t len=0;
 if(!z3_widget_instance_config(w,&json,&len)&&json&&len){
  yyjson_doc *doc=NULL;yyjson_val *o=config_root(json,len,&doc);
  v->show_date=value_bool(o,"date",true);
  if(doc)yyjson_doc_free(doc);
 }
 v->root=lv_obj_create(parent);no_scroll(v->root);
 lv_obj_set_style_pad_all(v->root,0,0);lv_obj_set_style_border_width(v->root,0,0);
 lv_obj_set_style_bg_opa(v->root,LV_OPA_TRANSP,0);no_click(v->root);
 v->time=lv_label_create(v->root);lv_obj_set_style_text_color(v->time,v->fg,0);
 lv_label_set_long_mode(v->time,LV_LABEL_LONG_DOT);
 v->date=lv_label_create(v->root);lv_obj_set_style_text_color(v->date,v->fg,0);
 lv_label_set_long_mode(v->date,LV_LABEL_LONG_DOT);
 lv_obj_set_size(v->root,LV_PCT(100),LV_PCT(100));
 *out=v;clock_render(v);return Z3_OK;
}
static void clock_resize(void *ctx,const z3_rect *r){clock_view *v=ctx;v->w=r->width;v->h=r->height;clock_render(v);}
static void clock_update(void *ctx,const z3_resource *r){
 clock_view *v=ctx;
 const char *t=text_of(field(r,"state_text")),*d=text_of(field(r,"date"));
 if(t)snprintf(v->time_text,sizeof v->time_text,"%s",t);
 if(d){
  unsigned year,month,day;
  if(strlen(d)==10&&sscanf(d,"%4u-%2u-%2u",&year,&month,&day)==3&&year>=1900&&year<=9999&&month>=1&&month<=12&&day>=1&&day<=31){
   struct tm date={.tm_year=(int)year-1900,.tm_mon=(int)month-1,.tm_mday=(int)day,.tm_hour=12,.tm_isdst=-1};
   static const char *const week_keys[]={"plugin.entity-ui.weekday.0","plugin.entity-ui.weekday.1","plugin.entity-ui.weekday.2","plugin.entity-ui.weekday.3","plugin.entity-ui.weekday.4","plugin.entity-ui.weekday.5","plugin.entity-ui.weekday.6"};
   static const char *const week[]={"周日","周一","周二","周三","周四","周五","周六"};
   if(mktime(&date)!=(time_t)-1)snprintf(v->date_text,sizeof v->date_text,"%02u-%02u %s",month,day,z3_tr(entity_i18n,week_keys[date.tm_wday],week[date.tm_wday]));
   else snprintf(v->date_text,sizeof v->date_text,"%s",d);
  }else snprintf(v->date_text,sizeof v->date_text,"%s",d);
 }
 clock_render(v);
}
static void clock_theme(void *ctx,const z3_theme *t){
 clock_view *v=ctx;v->fg=rgb565(t->text);
 lv_obj_set_style_text_color(v->time,v->fg,0);lv_obj_set_style_text_color(v->date,v->fg,0);
}
static void clock_visible(void *ctx,bool b){hide(((clock_view*)ctx)->root,!b);}
static void clock_destroy(void *ctx){lv_obj_delete(((clock_view*)ctx)->root);free(ctx);}

/* Status artwork comes from the host through the public SDK visual resource
 * interface (legacy Editor asset names for the original icons). */
static const char *status_icon_key(const char *key){
 static const struct {const char *key,*asset;} icons[]={
  {"temp","z3_temp_accent_21"},{"humidity","z3_humidity_accent_21"},
  {"particles","z3_particles_accent_21"},{"co2","z3_co2_accent_21"},{"flask","z3_flask_accent_21"},
  {"sensor","z3_sensor_on_20"},{"wifi","z3_wifi_accent_21"},{"bluetooth","z3_bluetooth_accent_26"},
  {"cloud","z3_cloud_accent_26"},{"ethernet","z3_ethernet_accent_21"},
  {"home","z3_home_accent_21"},{"zigbee","z3_zigbee_accent_26"},{"switch","z3_switch_on_20"}
 };
 if(!key)return NULL;
 if(!strncmp(key,"native-",7))key+=7;
 for(size_t i=0;i<sizeof icons/sizeof *icons;i++)if(!strcmp(key,icons[i].key))return icons[i].asset;
 return NULL;
}
extern const void *z3_temp_accent_21 __attribute__((weak));
extern const void *z3_humidity_accent_21 __attribute__((weak));
extern const void *z3_particles_accent_21 __attribute__((weak));
extern const void *z3_co2_accent_21 __attribute__((weak));
extern const void *z3_flask_accent_21 __attribute__((weak));
extern const void *z3_sensor_on_20 __attribute__((weak));
extern const void *z3_wifi_accent_21 __attribute__((weak));
extern const void *z3_bluetooth_accent_26 __attribute__((weak));
extern const void *z3_cloud_accent_26 __attribute__((weak));
extern const void *z3_ethernet_accent_21 __attribute__((weak));
extern const void *z3_home_accent_21 __attribute__((weak));
extern const void *z3_zigbee_accent_26 __attribute__((weak));
extern const void *z3_switch_on_20 __attribute__((weak));
static const void *weak_asset(const void **slot){return slot?*slot:NULL;}
static const void *legacy_icon(const char *asset){
 if(!asset)return NULL;
#define WEAK_ICON(slot) weak_asset((const void **)&(slot))
 if(!strcmp(asset,"z3_temp_accent_21"))return WEAK_ICON(z3_temp_accent_21);
 if(!strcmp(asset,"z3_humidity_accent_21"))return WEAK_ICON(z3_humidity_accent_21);
 if(!strcmp(asset,"z3_particles_accent_21"))return WEAK_ICON(z3_particles_accent_21);
 if(!strcmp(asset,"z3_co2_accent_21"))return WEAK_ICON(z3_co2_accent_21);
 if(!strcmp(asset,"z3_flask_accent_21"))return WEAK_ICON(z3_flask_accent_21);
 if(!strcmp(asset,"z3_sensor_on_20"))return WEAK_ICON(z3_sensor_on_20);
 if(!strcmp(asset,"z3_wifi_accent_21"))return WEAK_ICON(z3_wifi_accent_21);
 if(!strcmp(asset,"z3_bluetooth_accent_26"))return WEAK_ICON(z3_bluetooth_accent_26);
 if(!strcmp(asset,"z3_cloud_accent_26"))return WEAK_ICON(z3_cloud_accent_26);
 if(!strcmp(asset,"z3_ethernet_accent_21"))return WEAK_ICON(z3_ethernet_accent_21);
 if(!strcmp(asset,"z3_home_accent_21"))return WEAK_ICON(z3_home_accent_21);
 if(!strcmp(asset,"z3_zigbee_accent_26"))return WEAK_ICON(z3_zigbee_accent_26);
 if(!strcmp(asset,"z3_switch_on_20"))return WEAK_ICON(z3_switch_on_20);
#undef WEAK_ICON
 return NULL;
}
static const void *status_icon(z3_widget *host,const char *key){
 const char *asset=status_icon_key(key);
 const void *x=(host&&asset)?z3_widget_icon(host,asset,true):NULL;
 return x?x:legacy_icon(asset);
}
static void paint_icon(z3_widget *host,lv_obj_t *image,const char *key,lv_color_t color){
 const void *asset=status_icon(host,key);
 if(asset)lv_image_set_src(image,asset);
 hide(image,!asset);
 lv_obj_set_style_image_recolor(image,color,0);
 lv_obj_set_style_image_recolor_opa(image,LV_OPA_COVER,0);
}
/* ---- sensor ---- */
typedef struct{
 lv_obj_t *root,*icon,*name,*value;
 lv_color_t fg,muted,accent;
 int w,h;
 char name_text[48],value_text[64],name_override[48],unit_override[16],icon_override[32];
 char asset_key[48];
 z3_widget *host;
}sensor_view;
static void sensor_render(sensor_view *v){
 int h=v->h,top=(h-32)/2;
 if(top<0)top=0;
 int left=v->asset_key[0]?27:0,width=v->w>left?v->w-left:1;
 paint_icon(v->host,v->icon,v->asset_key,v->accent);
 lv_obj_set_pos(v->icon,0,h>21?(h-21)/2:0);
 lv_obj_set_style_text_font(v->name,font(v->host,11),0);
 lv_label_set_text(v->name,v->name_text);
 lv_obj_set_pos(v->name,left,top);lv_obj_set_size(v->name,width,14);
 lv_obj_set_style_text_font(v->value,font(v->host,h>=36?18:14),0);
 lv_label_set_text(v->value,v->value_text);
 lv_obj_set_pos(v->value,left,top+14);lv_obj_set_size(v->value,width,18);
}
static int sensor_create(z3_widget *w,void *parent,void **out){
 sensor_view *v=calloc(1,sizeof *v);if(!v)return Z3_FAILED;
 v->host=w;v->fg=lv_color_hex(0xe2e8f0);v->muted=lv_color_hex(0x64748b);v->accent=lv_color_hex(0x2563eb);v->w=140;v->h=40;
 strcpy(v->name_text,"--");strcpy(v->value_text,"--");
 const char *json=NULL;size_t len=0;
 if(!z3_widget_instance_config(w,&json,&len)&&json&&len){
  yyjson_doc *doc=NULL;yyjson_val *o=config_root(json,len,&doc);
  copy_text(o,"name",v->name_override,sizeof v->name_override);
  copy_text(o,"unit",v->unit_override,sizeof v->unit_override);
  copy_text(o,"icon",v->icon_override,sizeof v->icon_override);
  if(doc)yyjson_doc_free(doc);
 }
 v->root=lv_obj_create(parent);no_scroll(v->root);
 lv_obj_set_style_pad_all(v->root,0,0);lv_obj_set_style_border_width(v->root,0,0);
 lv_obj_set_style_bg_opa(v->root,LV_OPA_TRANSP,0);no_click(v->root);
 v->icon=lv_image_create(v->root);
 const char *k0=status_icon_key(v->icon_override[0]?v->icon_override:"sensor");snprintf(v->asset_key,sizeof v->asset_key,"%s",k0?k0:"");
 v->name=lv_label_create(v->root);lv_obj_set_style_text_color(v->name,v->muted,0);
 lv_label_set_long_mode(v->name,LV_LABEL_LONG_DOT);
 v->value=lv_label_create(v->root);lv_obj_set_style_text_color(v->value,v->fg,0);
 lv_label_set_long_mode(v->value,LV_LABEL_LONG_DOT);
 lv_obj_set_size(v->root,LV_PCT(100),LV_PCT(100));
 *out=v;sensor_render(v);return Z3_OK;
}
static void sensor_resize(void *ctx,const z3_rect *r){sensor_view *v=ctx;v->w=r->width;v->h=r->height;sensor_render(v);}
static void sensor_update(void *ctx,const z3_resource *r){
 sensor_view *v=ctx;
 const char *state=r&&r->quality==Z3_VALID?text_of(field(r,"state_text")):NULL,*unit=text_of(field(r,"unit"));
 if(!v->icon_override[0]){
  const char *klass=text_of(field(r,"device_class"));
  const char *key=klass&&!strcmp(klass,"humidity")?"humidity":klass&&!strcmp(klass,"pm25")?"particles":
   klass&&!strcmp(klass,"carbon_dioxide")?"co2":klass&&!strcmp(klass,"formaldehyde")?"flask":
   klass&&!strcmp(klass,"temperature")?"temp":unit&&(strstr(unit,"°C")||strstr(unit,"°F"))?"temp":"sensor";
  const char *k1=status_icon_key(key);snprintf(v->asset_key,sizeof v->asset_key,"%s",k1?k1:"");
 }
 char name[48]={0};
 if(r&&r->name[0])snprintf(name,sizeof name,"%.*s",(int)sizeof name-1,r->name);
 snprintf(v->name_text,sizeof v->name_text,"%s",v->name_override[0]?v->name_override:(name[0]?name:"--"));
 if(v->unit_override[0])unit=v->unit_override;
 if(state&&unit&&*unit)snprintf(v->value_text,sizeof v->value_text,"%s%s",state,unit);
 else snprintf(v->value_text,sizeof v->value_text,"%s",state?state:"--");
 sensor_render(v);
}
static void sensor_theme(void *ctx,const z3_theme *t){
 sensor_view *v=ctx;v->fg=rgb565(t->text);v->muted=rgb565(t->disabled);v->accent=rgb565(t->accent);
 lv_obj_set_style_text_color(v->name,v->muted,0);lv_obj_set_style_text_color(v->value,v->fg,0);
 sensor_render(v);
}
static void sensor_visible(void *ctx,bool b){hide(((sensor_view*)ctx)->root,!b);}
static void sensor_destroy(void *ctx){lv_obj_delete(((sensor_view*)ctx)->root);free(ctx);}

/* ---- connection ---- */
static const char *conn_slots[]={"wifi","bluetooth","cloud","ethernet","home","zigbee"};
/* Proper nouns (WiFi/HA/Zigbee) keep their spelling in every catalog. */
static const char *const conn_label_keys[]={"plugin.entity-ui.conn.wifi","plugin.entity-ui.conn.bluetooth","plugin.entity-ui.conn.cloud","plugin.entity-ui.conn.ethernet","plugin.entity-ui.conn.ha","plugin.entity-ui.conn.zigbee"};
static const char *const conn_labels[]={"WiFi","蓝牙","云","有线","HA","Zigbee"};
static const char *conn_label(int slot){return z3_tr(entity_i18n,conn_label_keys[slot],conn_labels[slot]);}
typedef struct{lv_obj_t *root;lv_obj_t *item[6];lv_color_t fg,on,off;int w,h,count;int slots[6];char names[6][48];int state[6];bool bound;char icon[32],name[48];z3_widget *host;}conn_view;
static void conn_render(conn_view *v){
 int w=v->w,h=v->h,n=v->count;
 if(n<1||h<8){for(int i=0;i<6;i++)hide(v->item[i],1);return;}
 int cell=w/n;
 for(int i=0;i<6;i++){
  hide(v->item[i],i>=n);
  if(i>=n)continue;
  lv_obj_t *box=v->item[i];
  lv_obj_t *icon=(lv_obj_t *)lv_obj_get_child(box,0);
  lv_obj_t *label=(lv_obj_t *)lv_obj_get_child(box,1);
  bool on=v->state[v->slots[i]]>0;
  paint_icon(v->host,icon,status_icon_key(v->bound?v->icon:conn_slots[v->slots[i]]),on?v->on:v->off);
  lv_label_set_text(label,v->names[i]);
  lv_obj_set_style_text_color(label,on?v->fg:v->off,0);
  lv_obj_set_pos(box,i*cell,0);lv_obj_set_size(box,cell,h);
 }
}
static void conn_state(conn_view *v){
 /* Per-item rebuild keeps the dot + label pair cheap and static. */
 for(int i=0;i<6;i++){
  if(v->item[i])lv_obj_delete(v->item[i]);
  v->item[i]=NULL;
 }
 for(int i=0;i<v->count;i++){
  lv_obj_t *box=lv_obj_create(v->root);no_scroll(box);no_click(box);
  lv_obj_set_style_pad_all(box,0,0);lv_obj_set_style_border_width(box,0,0);
  lv_obj_set_style_bg_opa(box,LV_OPA_TRANSP,0);
  lv_obj_set_flex_flow(box,LV_FLEX_FLOW_ROW);lv_obj_set_flex_align(box,LV_FLEX_ALIGN_START,LV_FLEX_ALIGN_CENTER,LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(box,3,0);
  lv_obj_t *icon=lv_image_create(box);no_click(icon);
  lv_obj_t *label=lv_label_create(box);
  lv_obj_set_style_text_font(label,font(v->host,11),0);
  lv_label_set_text(label,v->names[i]);
  v->item[i]=box;
 }
 conn_render(v);
}
static int conn_create(z3_widget *w,void *parent,void **out){
 conn_view *v=calloc(1,sizeof *v);if(!v)return Z3_FAILED;
 v->host=w;v->fg=lv_color_hex(0xe2e8f0);v->on=lv_color_hex(0x2dd4bf);v->off=lv_color_hex(0x64748b);
 v->w=200;v->h=40;v->bound=true;
 v->count=v->bound?1:6;
 strcpy(v->icon,"switch");
 for(int i=0;i<6;i++){v->slots[i]=i;v->state[i]=1;snprintf(v->names[i],sizeof v->names[i],"%s",conn_label(i));}
 const char *json=NULL;size_t len=0;
 if(!z3_widget_instance_config(w,&json,&len)&&json&&len){
  yyjson_doc *doc=NULL;yyjson_val *o=config_root(json,len,&doc);
  yyjson_val *services=yyjson_obj_get(o,"services");
  copy_text(o,"icon",v->icon,sizeof v->icon);
  copy_text(o,"name",v->name,sizeof v->name);
  if(!v->bound&&yyjson_is_arr(services)&&yyjson_arr_size(services)>=1&&yyjson_arr_size(services)<=6){
   v->count=0;
   yyjson_val *it;size_t idx,max;yyjson_arr_foreach(services,idx,max,it){
    const char *s=yyjson_get_str(it);if(!s)continue;
    for(int k=0;k<6;k++)if(!strcmp(s,conn_slots[k])&&v->count<6){v->slots[v->count]=k;snprintf(v->names[v->count++],sizeof v->names[0],"%s",conn_label(k));break;}
   }
   if(!v->count){v->count=6;for(int i=0;i<6;i++){v->slots[i]=i;snprintf(v->names[i],sizeof v->names[0],"%s",conn_label(i));}}
  }
  yyjson_val *labels=yyjson_obj_get(o,"labels");
  if(yyjson_is_obj(labels))for(int j=0;j<v->count;j++){
   yyjson_val *l=yyjson_obj_get(labels,conn_slots[v->slots[j]]);
   const char *s=yyjson_get_str(l);
   if(s&&strlen(s)<sizeof v->names[0])snprintf(v->names[j],sizeof v->names[0],"%s",s);
  }
  if(doc)yyjson_doc_free(doc);
 }
 v->root=lv_obj_create(parent);no_scroll(v->root);
 lv_obj_set_style_pad_all(v->root,0,0);lv_obj_set_style_border_width(v->root,0,0);
 lv_obj_set_style_bg_opa(v->root,LV_OPA_TRANSP,0);no_click(v->root);
 lv_obj_set_size(v->root,LV_PCT(100),LV_PCT(100));
 if(v->bound){v->state[0]=0;snprintf(v->names[0],sizeof v->names[0],"%s",v->name[0]?v->name:"--");}
 conn_state(v);*out=v;return Z3_OK;
}
static void conn_resize(void *ctx,const z3_rect *r){conn_view *v=ctx;v->w=r->width;v->h=r->height;conn_render(v);}
static void conn_update(void *ctx,const z3_resource *r){
 conn_view *v=ctx;
 if(r&&v->bound&&!strcmp(r->type,"connections")){
  v->bound=false;v->count=6;
  for(int k=0;k<6;k++)snprintf(v->names[k],sizeof v->names[k],"%s",conn_label(k));
  conn_state(v);
 }
 if(v->bound){
  const z3_value *on=field(r,"power");
  if(!on||on->kind!=Z3_V_BOOL)on=field(r,"on");
  const char *state=text_of(field(r,"state_text"));
  bool valid=r&&r->quality==Z3_VALID;
  bool muted=state&&(!strcmp(state,"off")||!strcmp(state,"0")||!strcmp(state,"false")||
      !strcmp(state,"offline")||!strcmp(state,"disconnected")||!strcmp(state,"unavailable")||!strcmp(state,"unknown"));
  v->state[0]=valid&&(on&&on->kind==Z3_V_BOOL?on->as.b:state&&*state&&!muted);
  snprintf(v->names[0],sizeof v->names[0],"%.*s",(int)sizeof v->names[0]-1,v->name[0]?v->name:r&&r->name[0]?r->name:"--");
  conn_render(v);return;
 }
 const z3_value *p=field(r,"state_text");
 const char *json=text_of(p);
 if(!json)return;
 yyjson_doc *doc=yyjson_read(json,strlen(json),0);
 yyjson_val *o=doc?yyjson_doc_get_root(doc):NULL;
 if(yyjson_is_obj(o))for(int i=0;i<6;i++){yyjson_val *s=yyjson_obj_get(o,conn_slots[i]);if(yyjson_is_int(s))v->state[i]=yyjson_get_int(s);}
 yyjson_doc_free(doc);
 conn_render(v);
}
static void conn_theme(void *ctx,const z3_theme *t){
 conn_view *v=ctx;v->fg=rgb565(t->text);v->on=rgb565(t->accent);v->off=rgb565(t->disabled);
 conn_render(v);
}
static void conn_visible(void *ctx,bool b){hide(((conn_view*)ctx)->root,!b);}
static void conn_destroy(void *ctx){lv_obj_delete(((conn_view*)ctx)->root);free(ctx);}

/* ---- text ---- */
typedef struct{lv_obj_t *root,*label;lv_color_t fg;int w,h;char text[64];z3_widget *host;}text_view;
static void text_render(text_view *v){
 int w=v->w,h=v->h;
 lv_obj_set_style_text_font(v->label,font(v->host,h>=36?14:11),0);
 lv_obj_set_style_text_align(v->label,LV_TEXT_ALIGN_LEFT,0);
 lv_label_set_text(v->label,v->text);
 lv_obj_set_pos(v->label,0,(h-14)/2);lv_obj_set_size(v->label,w,h<14?h:14);
}
static int text_create(z3_widget *w,void *parent,void **out){
 text_view *v=calloc(1,sizeof *v);if(!v)return Z3_FAILED;
 v->host=w;v->fg=lv_color_hex(0xe2e8f0);v->w=100;v->h=40;strcpy(v->text,"");
 const char *json=NULL;size_t len=0;
 if(!z3_widget_instance_config(w,&json,&len)&&json&&len){
  yyjson_doc *doc=NULL;yyjson_val *o=config_root(json,len,&doc);
  copy_text(o,"text",v->text,sizeof v->text);
  if(doc)yyjson_doc_free(doc);
 }
 v->root=lv_obj_create(parent);no_scroll(v->root);
 lv_obj_set_style_pad_all(v->root,0,0);lv_obj_set_style_border_width(v->root,0,0);
 lv_obj_set_style_bg_opa(v->root,LV_OPA_TRANSP,0);no_click(v->root);
 v->label=lv_label_create(v->root);lv_obj_set_style_text_color(v->label,v->fg,0);
 lv_label_set_long_mode(v->label,LV_LABEL_LONG_DOT);
 lv_obj_set_size(v->root,LV_PCT(100),LV_PCT(100));
 *out=v;text_render(v);return Z3_OK;
}
static void text_resize(void *ctx,const z3_rect *r){text_view *v=ctx;v->w=r->width;v->h=r->height;text_render(v);}
static void text_update(void *ctx,const z3_resource *r){
 text_view *v=ctx;
 const char *s=text_of(field(r,"state_text"));
 if(s)snprintf(v->text,sizeof v->text,"%s",s);
 text_render(v);
}
static void text_theme(void *ctx,const z3_theme *t){
 text_view *v=ctx;v->fg=rgb565(t->text);lv_obj_set_style_text_color(v->label,v->fg,0);
}
static void text_visible(void *ctx,bool b){hide(((text_view*)ctx)->root,!b);}
static void text_destroy(void *ctx){lv_obj_delete(((text_view*)ctx)->root);free(ctx);}

static const z3_widget_factory z3_statusbar_factories[]={
 {Z3_SDK_V2,"statusbar.clock","lvgl9","clock",NULL,clock_create,clock_resize,clock_update,clock_theme,clock_visible,clock_destroy},
 {Z3_SDK_V2,"statusbar.sensor","lvgl9","sensor",NULL,sensor_create,sensor_resize,sensor_update,sensor_theme,sensor_visible,sensor_destroy},
 {Z3_SDK_V2,"statusbar.connection","lvgl9",NULL,NULL,conn_create,conn_resize,conn_update,conn_theme,conn_visible,conn_destroy},
 {Z3_SDK_V2,"statusbar.text","lvgl9","text",NULL,text_create,text_resize,text_update,text_theme,text_visible,text_destroy},
};
size_t z3_statusbar_factory_count(void){return sizeof z3_statusbar_factories/sizeof z3_statusbar_factories[0];}
const z3_widget_factory *z3_statusbar_factory_at(size_t ordinal){
 return ordinal<z3_statusbar_factory_count()?&z3_statusbar_factories[ordinal]:NULL;
}

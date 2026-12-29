#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "free_card_overrides.h"
#include "free_card_adapter.h"
#include "entity_i18n.h"
#include "entity_card_templates.h"
#include "freelayout_catalog.h"
#include "z3_theme_palette.h"
#include "slider_style.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <limits.h>
/* Migration adapter: uses original model/renderer; no legacy provider calls. */
typedef struct {char value[Z3_CHOICE_VALUE_CAP],label[Z3_CHOICE_LABEL_CAP];} choice;
typedef struct {
 z3_widget *host; lv_obj_t *outer,*root; z3_free_card_view_t *view;
 /* Card background tap relay (host detail open), re-applied per rebuild. */
 /* Keep only used entries; the original renderer owns its full model.
  * Store header and trailing style properties byte-for-byte. */
 char domain[sizeof(((z3_free_card_t *)0)->domain)]; size_t count;
 unsigned char header[offsetof(z3_free_card_t,elements)];
 unsigned char style[sizeof(z3_free_card_t)-offsetof(z3_free_card_t,name_color)];
 int bg_alpha; /* from spec: 0 = fully transparent (host detail embed) */
 ha_fl_item_t *elements; z3_free_item_meta_t *meta;
 z3_free_card_asset_fn asset; void *user; z3_i18n *i18n;
 char background_path[190];
 bool hide_name,standard_header;
 unsigned caps; bool online,power,oscillating,visible; struct {double value,step,lo,hi;bool known;} temperatures[3];
 bool dual; int fan_step,fan_count;
 choice options[3][8]; int counts[3];
 /* A colour dialog is allocated only while open. Values are a draft, never
  * published as observed state. Each mode starts from its own readback. */
 unsigned color_modes, color_known[3]; int color_initial[3][3]; uint64_t color_revision;
 lv_obj_t *color_dialog,*color_rows,*color_apply,*color_status;
 /* Why the last tap changed nothing, on the card for a moment. */
 lv_obj_t *hint;lv_timer_t *hint_timer;uint32_t hint_at;
 lv_obj_t *color_sliders[3],*color_labels[3];
 unsigned color_mode,color_draft_known; int color_draft[3];
 /* Caption localization is a one-shot subtree scan; redone only when the
  * locale instance or the view changes. */
 bool captions_done;
 /* attributes_json template source: parsed doc cached on the card and reused
  * while the resource keeps the same buffer pointer+length (each republish
  * lands at a new address, which invalidates the cache). */
 yyjson_doc *attr_doc;yyjson_val *attr_root;const char *attr_src;size_t attr_len;
} card;
extern lv_font_t *z3_px11 __attribute__((weak));
extern lv_font_t *z3_px12 __attribute__((weak));
extern lv_font_t *z3_px13 __attribute__((weak));
extern lv_font_t *z3_px14 __attribute__((weak));
extern lv_font_t *z3_px18 __attribute__((weak));
extern lv_font_t *z3_px20 __attribute__((weak));
extern lv_font_t *z3_px24 __attribute__((weak));
extern lv_font_t *z3_px34 __attribute__((weak));
extern lv_font_t *z3_bold24 __attribute__((weak));
extern lv_font_t *z3_bold26 __attribute__((weak));
extern lv_font_t *z3_bold62 __attribute__((weak));
static lv_font_t *weak_font(lv_font_t **slot){return slot?*slot:NULL;}
static const lv_font_t *card_font_opt(const card *c,unsigned px,int emphasis){
 const lv_font_t *f=(c&&c->host)?(const lv_font_t *)z3_widget_font(c->host,
  emphasis?Z3_WIDGET_FONT_EMPHASIS:Z3_WIDGET_FONT_REGULAR,px):NULL;
 if(f)return f;
#define WEAK_FONT(slot) weak_font(&(slot))
 if(emphasis){if(px>=62)return WEAK_FONT(z3_bold62);if(px>=26)return WEAK_FONT(z3_bold26)?WEAK_FONT(z3_bold26):WEAK_FONT(z3_px24);return WEAK_FONT(z3_bold24);}
 switch(px){case 11:return WEAK_FONT(z3_px11);case 12:return WEAK_FONT(z3_px12);case 13:return WEAK_FONT(z3_px13);
 case 14:return WEAK_FONT(z3_px14);case 18:return WEAK_FONT(z3_px18);case 20:return WEAK_FONT(z3_px20);
 case 24:return WEAK_FONT(z3_px24);case 34:return WEAK_FONT(z3_px34);default:return NULL;}
#undef WEAK_FONT
}
static const lv_font_t *card_font(const card *c,unsigned px,int emphasis){
 const lv_font_t *f=card_font_opt(c,px,emphasis);
 return f?f:(const lv_font_t *)&lv_font_montserrat_14;
}
static uint32_t rgb565_888(uint16_t v){return (uint32_t)((((v>>11)&31u)*255u/31u)<<16)|(((v>>5)&63u)*255u/63u)<<8|((v&31u)*255u/31u);}
static unsigned channel_luma(uint32_t c){return (((c>>16)&255u)*77u+((c>>8)&255u)*150u+((c&255u)*29u))>>8;}
static uint16_t theme565(uint32_t rgb){
 return (uint16_t)(((rgb>>8)&0xf800u)|((rgb>>5)&0x07e0u)|((rgb>>3)&0x001fu));
}
static void apply_public_theme(const z3_theme *t){
 if(!t||(!t->background&&!t->card&&!t->text&&!t->accent&&!t->disabled))return;
 z3_theme_palette_t p;
 /* The SDK exposes only five RGB565 values. Recover the exact preset so the
  * border, switch track, control surface and active tint keep their own roles. */
 static const char *const ids[]={"dark","light","mint","warm"};
 for(size_t i=0;i<sizeof ids/sizeof ids[0];i++){
  if(!z3_theme_preset(ids[i],&p)&&theme565(p.background)==t->background&&
     theme565(p.card)==t->card&&theme565(p.ink)==t->text&&
     theme565(p.accent)==t->accent&&theme565(p.muted)==t->disabled){
   z3_theme_install(&p);
   return;
  }
 }
 if(z3_theme_preset(channel_luma(rgb565_888(t->background))<128?"dark":"light",&p))return;
 p.background=rgb565_888(t->background);p.card=rgb565_888(t->card);p.surface=p.card;
 p.ink=rgb565_888(t->text);p.accent=rgb565_888(t->accent);p.muted=rgb565_888(t->disabled);
 p.offline=p.muted;p.control_fg=p.ink;p.control_bg=p.card;p.border=p.card_alt;
 p.accent_fg=channel_luma(p.accent)>140?0x000000:0xffffff;p.active_tint=p.accent;p.switch_off=p.muted;
 z3_theme_install(&p);
}
static const char *action_for(const char *id,const char *domain){
 if(!strcmp(id,"power")&&(!strcmp(domain,"light")||!strcmp(domain,"climate")||!strcmp(domain,"fan")||!strcmp(domain,"switch")||!strcmp(domain,"input_boolean")||!strcmp(domain,"humidifier")))return "set_power";
 if(!strcmp(domain,"light")){if(!strcmp(id,"brightness"))return "set_brightness";if(!strcmp(id,"color_temp"))return "set_color_temperature";if(!strcmp(id,"hue"))return "set_hue";if(!strcmp(id,"saturation"))return "set_saturation";}
 if(!strcmp(domain,"climate")){if(!strcmp(id,"target"))return "set_temperature";if(!strcmp(id,"target_low"))return "set_heating_temperature";if(!strcmp(id,"target_high"))return "set_cooling_temperature";if(!strcmp(id,"mode"))return "set_hvac_mode";if(!strcmp(id,"fan_mode"))return "set_hvac_fan";}
 if(!strcmp(domain,"fan")){if(!strcmp(id,"speed")||!strcmp(id,"fan_percent"))return "set_fan_percent";if(!strcmp(id,"oscillating"))return "set_oscillating";if(!strcmp(id,"preset"))return "set_fan_preset";}
 if(!strcmp(domain,"cover")){if(!strcmp(id,"position")||!strcmp(id,"open")||!strcmp(id,"close"))return "set_cover_position";if(!strcmp(id,"stop"))return "stop_cover";}
 return NULL;
}
static bool control(ha_fl_type_t t){return t==HA_FL_POWER||t==HA_FL_BUTTON||t==HA_FL_SLIDER||t==HA_FL_SEGMENTED||t==HA_FL_STEPPER;}
static double num(const z3_resource *r,const char *key,double fallback){const z3_value *v=z3_resource_field(r,key);return !v?fallback:v->kind==Z3_V_INT?(double)v->as.i:v->kind==Z3_V_REAL?v->as.real:fallback;}
static bool boolean(const z3_resource *r,const char *key){const z3_value *v=z3_resource_field(r,key);return v&&v->kind==Z3_V_BOOL&&v->as.b;}
static const char *str(const z3_resource *r,const char *key){const z3_value *v=z3_resource_field(r,key);return v&&v->kind==Z3_V_STRING?v->as.text:"";}
static const char *display_state(card *c,const char *raw){
 if(!strcmp(c->domain,"weather")){char key[128];snprintf(key,sizeof key,"plugin.entity-ui.weather.%s",raw);return z3_tr(c->i18n,key,raw);}
 /* Semantic keys: the raw state names alone collide across domains (open/closed). */
 static const struct {const char *raw,*suffix,*text;} states[]={
  {"on","state.power.on","已开启"},{"off","state.power.off","已关闭"},{"open","state.cover.open","已打开"},{"closed","state.cover.closed","已关闭"},{"opening","state.cover.opening","打开中"},{"closing","state.cover.closing","关闭中"},{"cool","state.climate.cool","制冷"},{"heat","state.climate.heat","制热"},{"auto","state.climate.auto","自动"},{"dry","state.climate.dry","除湿"},{"fan_only","state.climate.fan","送风"}};
 for(size_t i=0;i<sizeof states/sizeof states[0];i++){
  if(!strcmp(raw,states[i].raw)){
   char key[64];snprintf(key,sizeof key,"plugin.entity-ui.%s",states[i].suffix);
   return z3_tr(c->i18n,key,states[i].text);
  }
 }
 return raw;
}
static int temperature_slot(const char *id){return !strcmp(id,"target")?0:!strcmp(id,"target_low")?1:!strcmp(id,"target_high")?2:-1;}
static const char *temperature_ids[]={"target","target_low","target_high"};
static const char *temperature_fields[]={"target_temperature","target_temperature_low","target_temperature_high"};
static const char *temperature_steps[]={"temperature_step","heating_temperature_step","cooling_temperature_step"};
static int option_slot(const char *id){return !strcmp(id,"mode")?0:!strcmp(id,"fan_mode")?1:!strcmp(id,"preset")?2:-1;}
/* The combined colour actions use the existing string-valued SDK contract.
 * RGB has no observed readback; never infer RGB from HS/XY. XY uses 4 decimal
 * places in the editor; the device's Action handler still owns gamut/step
 * validation. The modal is discarded on revision changes or widget hiding. */
static const char *color_actions[]={"set_color_hs","set_color_xy","set_color_rgb"};
static const char *color_names[]={"HS","XY","RGB"};
static const char *color_keys[3][3]={{"hue","saturation",NULL},{"color_x","color_y",NULL},{NULL,NULL,NULL}};
static const char *color_channels[3][3]={{"H","S",NULL},{"x","y",NULL},{"R","G","B"}};
static const int color_max[3][3]={{360,100,0},{10000,10000,0},{255,255,255}};
static unsigned color_count(unsigned mode){return mode==2?3:2;}
static bool color_control(const card *c,const char *id){return !strcmp(c->domain,"light")&&!strcmp(id,"color");}
static void color_closed(lv_event_t *e){card *c=lv_event_get_user_data(e);c->color_dialog=NULL;c->color_rows=NULL;c->color_apply=NULL;c->color_status=NULL;}
static void color_close(card *c){if(c->color_dialog)lv_obj_delete(c->color_dialog);}
static void color_cancel(lv_event_t *e){color_close(lv_event_get_user_data(e));}
static bool color_valid(const card *c){
 unsigned mode=c->color_mode,count=color_count(mode);if(c->color_draft_known!=((1u<<count)-1))return false;
 for(unsigned i=0;i<count;i++)if(c->color_draft[i]<0||c->color_draft[i]>color_max[mode][i])return false;
 if(mode==1)return c->color_draft[1]>0&&c->color_draft[0]+c->color_draft[1]<=10000;
 if(mode==2)return c->color_draft[0]||c->color_draft[1]||c->color_draft[2];
 return true;
}
static void color_show_draft(card *c){
 for(unsigned i=0;i<color_count(c->color_mode);i++){
  char text[40];int n=c->color_draft[i];const char *key=color_channels[c->color_mode][i];
  if(!(c->color_draft_known&(1u<<i)))snprintf(text,sizeof text,"%s  --",key);
  else if(c->color_mode==1)snprintf(text,sizeof text,"%s  %d.%04d",key,n/10000,n%10000);
  else snprintf(text,sizeof text,"%s  %d",key,n);
  lv_label_set_text(c->color_labels[i],text);
 }
 if(color_valid(c))lv_obj_remove_state(c->color_apply,LV_STATE_DISABLED);else lv_obj_add_state(c->color_apply,LV_STATE_DISABLED);
 lv_label_set_text(c->color_status,color_valid(c)?z3_tr(c->i18n,"plugin.entity-ui.color.draft","待应用参数"):z3_tr(c->i18n,"plugin.entity-ui.color.incomplete","请选择全部有效颜色参数"));
}
static void color_edit(lv_event_t *e){
 card *c=lv_event_get_user_data(e);if(!c->color_dialog||!c->online||!c->visible)return;
 for(unsigned i=0;i<color_count(c->color_mode);i++)if(lv_event_get_target(e)==c->color_sliders[i]){
  c->color_draft[i]=lv_slider_get_value(c->color_sliders[i]);c->color_draft_known|=1u<<i;color_show_draft(c);return;
 }
}
static void color_apply(lv_event_t *e){
 card *c=lv_event_get_user_data(e);if(!c->color_dialog||!c->online||!c->visible||!(c->color_modes&(1u<<c->color_mode))||!color_valid(c))return;
 z3_value v={.kind=Z3_V_STRING};int *n=c->color_draft;
 if(c->color_mode==0)snprintf(v.as.text,sizeof v.as.text,"{\"hue\":%d,\"saturation\":%d}",n[0],n[1]);
 else if(c->color_mode==1)snprintf(v.as.text,sizeof v.as.text,"{\"x\":%d.%04d,\"y\":%d.%04d}",n[0]/10000,n[0]%10000,n[1]/10000,n[1]%10000);
 else snprintf(v.as.text,sizeof v.as.text,"{\"r\":%d,\"g\":%d,\"b\":%d}",n[0],n[1],n[2]);
 uint64_t task=0;int rc=z3_widget_action(c->host,color_actions[c->color_mode],&v,&task);
 if(!rc)color_close(c);else lv_label_set_text(c->color_status,z3_tr(c->i18n,"plugin.entity-ui.color.rejected","请求未接受，请刷新后重试"));
}
static void color_select_mode(card *c,unsigned mode){
 if(mode>=3||!(c->color_modes&(1u<<mode)))return;
 c->color_mode=mode;c->color_draft_known=c->color_known[mode];memcpy(c->color_draft,c->color_initial[mode],sizeof c->color_draft);
 lv_obj_clean(c->color_rows);memset(c->color_sliders,0,sizeof c->color_sliders);memset(c->color_labels,0,sizeof c->color_labels);
 for(unsigned i=0;i<color_count(mode);i++){
  lv_obj_t *label=lv_label_create(c->color_rows);c->color_labels[i]=label;lv_obj_set_width(label,LV_PCT(100));
  lv_obj_t *slider=lv_slider_create(c->color_rows);c->color_sliders[i]=slider;lv_obj_set_name(slider,color_channels[mode][i]);lv_obj_set_size(slider,LV_PCT(94),16);
  lv_obj_set_ext_click_area(slider,14);
  entity_slider_geometry(slider,16);
  entity_slider_style(slider,lv_color_hex(z3_theme_current()->accent),false);
  lv_obj_set_style_bg_color(slider,lv_color_hex(z3_theme_current()->switch_off),0);
  lv_obj_set_style_bg_opa(slider,LV_OPA_COVER,0);
  lv_obj_set_style_radius(slider,LV_RADIUS_CIRCLE,0);
  lv_slider_set_range(slider,0,color_max[mode][i]);lv_slider_set_value(slider,c->color_draft[i],LV_ANIM_OFF);
  lv_obj_add_event_cb(slider,color_edit,LV_EVENT_VALUE_CHANGED,c);lv_obj_add_event_cb(slider,color_edit,LV_EVENT_RELEASED,c);
 }
 color_show_draft(c);
}
static void color_switch(lv_event_t *e){
 card *c=lv_event_get_user_data(e);unsigned selected=lv_dropdown_get_selected(lv_event_get_target(e));
 for(unsigned i=0;i<3;i++)if(c->color_modes&(1u<<i)){if(!selected){color_select_mode(c,i);return;}selected--;}
}
static lv_obj_t *color_button(lv_obj_t *parent,const char *name,const char *text,lv_event_cb_t cb,card *c){
 lv_obj_t *b=lv_button_create(parent);lv_obj_set_name(b,name);lv_obj_set_size(b,LV_PCT(46),40);lv_obj_t *l=lv_label_create(b);lv_label_set_text(l,text);lv_obj_center(l);lv_obj_add_event_cb(b,cb,LV_EVENT_CLICKED,c);return b;
}
static void color_open(card *c){
 if(c->color_dialog||!c->color_modes||!c->online||!c->visible)return;
 const z3_theme_palette_t *p=z3_theme_current();lv_display_t *display=lv_obj_get_display(c->outer);
 lv_obj_t *overlay=lv_obj_create(lv_display_get_layer_top(display));c->color_dialog=overlay;lv_obj_set_name(overlay,"z3_color_dialog");lv_obj_set_size(overlay,LV_PCT(100),LV_PCT(100));lv_obj_center(overlay);lv_obj_set_scrollable(overlay,false);lv_obj_set_style_bg_color(overlay,lv_color_black(),0);lv_obj_set_style_bg_opa(overlay,LV_OPA_50,0);lv_obj_set_style_border_width(overlay,0,0);lv_obj_set_style_pad_all(overlay,0,0);lv_obj_add_event_cb(overlay,color_closed,LV_EVENT_DELETE,c);
 lv_obj_t *panel=lv_obj_create(overlay);lv_obj_set_size(panel,LV_PCT(92),LV_PCT(92));lv_obj_set_style_max_width(panel,440,0);lv_obj_set_style_max_height(panel,420,0);lv_obj_center(panel);lv_obj_set_flex_flow(panel,LV_FLEX_FLOW_COLUMN);lv_obj_set_style_pad_all(panel,12,0);lv_obj_set_style_pad_row(panel,8,0);lv_obj_set_style_bg_color(panel,lv_color_hex(p->card),0);lv_obj_set_style_text_color(panel,lv_color_hex(p->ink),0);lv_obj_set_style_text_font(panel,card_font(c,14,0),0);
 lv_obj_t *title=lv_label_create(panel);lv_label_set_text(title,z3_tr(c->i18n,"plugin.entity-ui.caption.hue","颜色"));
 lv_obj_t *mode=lv_dropdown_create(panel);lv_obj_set_name(mode,"z3_color_mode");lv_obj_set_width(mode,LV_PCT(100));char options[16]="";unsigned first=3;
 for(unsigned i=0;i<3;i++)if(c->color_modes&(1u<<i)){if(first==3)first=i;else strcat(options,"\n");strcat(options,color_names[i]);}
 lv_dropdown_set_options(mode,options);lv_obj_add_event_cb(mode,color_switch,LV_EVENT_VALUE_CHANGED,c);
 c->color_rows=lv_obj_create(panel);lv_obj_set_width(c->color_rows,LV_PCT(100));lv_obj_set_height(c->color_rows,LV_SIZE_CONTENT);lv_obj_set_style_bg_opa(c->color_rows,LV_OPA_TRANSP,0);lv_obj_set_style_border_width(c->color_rows,0,0);lv_obj_set_style_pad_all(c->color_rows,6,0);lv_obj_set_style_pad_row(c->color_rows,8,0);lv_obj_set_scrollable(c->color_rows,false);lv_obj_set_flex_flow(c->color_rows,LV_FLEX_FLOW_COLUMN);
 c->color_status=lv_label_create(panel);lv_obj_set_name(c->color_status,"z3_color_status");lv_obj_set_width(c->color_status,LV_PCT(100));lv_label_set_long_mode(c->color_status,LV_LABEL_LONG_WRAP);
 lv_obj_t *buttons=lv_obj_create(panel);lv_obj_set_size(buttons,LV_PCT(100),46);lv_obj_set_style_bg_opa(buttons,LV_OPA_TRANSP,0);lv_obj_set_style_border_width(buttons,0,0);lv_obj_set_style_pad_all(buttons,0,0);lv_obj_set_scrollable(buttons,false);lv_obj_set_flex_flow(buttons,LV_FLEX_FLOW_ROW);lv_obj_set_flex_align(buttons,LV_FLEX_ALIGN_SPACE_BETWEEN,LV_FLEX_ALIGN_CENTER,LV_FLEX_ALIGN_CENTER);
 color_button(buttons,"z3_color_cancel",z3_tr(c->i18n,"plugin.entity-ui.color.cancel","取消"),color_cancel,c);c->color_apply=color_button(buttons,"z3_color_apply",z3_tr(c->i18n,"plugin.entity-ui.color.apply","应用"),color_apply,c);
 color_select_mode(c,first);
}
static void color_sync(card *c,const z3_resource *r){
 unsigned modes=0;if(c->online&&!strcmp(c->domain,"light"))for(unsigned i=0;i<3;i++){
  const z3_action_spec *a=z3_resource_action(r,color_actions[i]);if(a&&a->argument==Z3_V_STRING)modes|=1u<<i;
 }
 if(c->color_dialog&&(!modes||modes!=c->color_modes||r->revision!=c->color_revision))color_close(c);
 c->color_modes=modes;c->color_revision=r?r->revision:0;
 memset(c->color_known,0,sizeof c->color_known);memset(c->color_initial,0,sizeof c->color_initial);
 if(!modes)return;
 for(unsigned mode=0;mode<2;mode++)if(modes&(1u<<mode))for(unsigned i=0;i<2;i++){
  double v=num(r,color_keys[mode][i],NAN);if(mode==1)v*=10000;
  if(isfinite(v)&&v>=0&&v<=color_max[mode][i]&&(mode==1||v==floor(v))){c->color_initial[mode][i]=(int)lround(v);c->color_known[mode]|=1u<<i;}
 }
}
#define HINT_MS 1800u
static void hint_tick(lv_timer_t *t){card *c=lv_timer_get_user_data(t);if(lv_tick_elaps(c->hint_at)<HINT_MS)return;lv_obj_set_hidden(c->hint,true);lv_timer_pause(t);}
/* Shown for a moment on the card itself: offline, the state changed under the tap,
 * too many requests, or not accepted. The card never shows a state Core has not confirmed. */
static void hint(card *c,int rc){
 /* zh stays the caller fallback; every other locale resolves through the catalog. */
 static const struct {int rc;const char *key,*zh;} texts[]={{Z3_OFFLINE,"plugin.entity-ui.card.offline","设备离线，操作未发送"},{Z3_CONFLICT,"plugin.entity-ui.card.stale","状态已变化，请重试"},{Z3_LIMIT,"plugin.entity-ui.card.busy","操作太频繁，请稍后"}};
 static const char *const rejected[]={"plugin.entity-ui.card.rejected","操作未接受"};
 const char *key=rejected[0];const char *zh=rejected[1];
 for(size_t i=0;i<sizeof texts/sizeof *texts;i++)if(texts[i].rc==rc){key=texts[i].key;zh=texts[i].zh;}
 if(!c->root||!lv_obj_is_valid(c->root))return;
 if(!c->hint){
  const z3_theme_palette_t *t=z3_theme_current();
  c->hint=lv_label_create(c->root);lv_obj_remove_style_all(c->hint);
  lv_obj_set_style_bg_color(c->hint,lv_color_hex(t->active_tint),0);lv_obj_set_style_bg_opa(c->hint,LV_OPA_COVER,0);lv_obj_set_style_radius(c->hint,8,0);
  lv_obj_set_style_pad_hor(c->hint,10,0);lv_obj_set_style_pad_ver(c->hint,4,0);lv_obj_set_style_text_font(c->hint,card_font(c,14,0),0);lv_obj_set_style_text_color(c->hint,lv_color_hex(t->accent),0);
  lv_obj_set_hidden(c->hint,true);c->hint_timer=lv_timer_create(hint_tick,200,c);
 }
 lv_label_set_text(c->hint,z3_tr(c->i18n,key,zh));lv_obj_set_hidden(c->hint,false);lv_obj_align(c->hint,LV_ALIGN_TOP_RIGHT,-10,8);lv_obj_move_foreground(c->hint);
 c->hint_at=lv_tick_get();lv_timer_resume(c->hint_timer);
}
static void fire(void *user,const char *entity,const char *id,const char *kind,int value){
 (void)entity;(void)kind;card *c=user;if(!c->visible)return;if(!c->online){hint(c,Z3_OFFLINE);return;}if(color_control(c,id)){color_open(c);return;}const char *action=action_for(id,c->domain);if(!action)return;
 z3_value v={.kind=Z3_V_INT,.as.i=value};
 if(!strcmp(id,"power")){v.kind=Z3_V_BOOL;v.as.b=!c->power;}
 else if(!strcmp(id,"oscillating")){v.kind=Z3_V_BOOL;v.as.b=!c->oscillating;}
 else if(temperature_slot(id)>=0){int i=temperature_slot(id);if(!c->temperatures[i].known||c->temperatures[i].step<=0||(value!=-1&&value!=1))return;v.kind=Z3_V_REAL;v.as.real=c->temperatures[i].value+value*c->temperatures[i].step;if(!isfinite(v.as.real)||v.as.real<c->temperatures[i].lo-1e-6||v.as.real>c->temperatures[i].hi+1e-6)return;}
 else if(!strcmp(id,"open"))v.as.i=100;else if(!strcmp(id,"close"))v.as.i=0;else if(!strcmp(id,"stop"))v.kind=Z3_V_NULL;
 else if(!strcmp(id,"speed")){if(value<0||value>=c->fan_count)return;v.as.i=(value+1)*c->fan_step;if(value+1>=c->fan_count||v.as.i>100)v.as.i=100;}
 else if(option_slot(id)>=0){int slot=option_slot(id);if(value<0||value>=c->counts[slot])return;v.kind=Z3_V_STRING;if(z3_copy_string(v.as.text,sizeof v.as.text,c->options[slot][value].value))return;}
 uint64_t task=0;int rc=z3_widget_action(c->host,action,&v,&task);if(rc)hint(c,rc);
}
static const void *asset(void *u,const char *id){
 card *c=u;if(!id||!*id)return NULL;
 /* Check the configured semantic key before falling back to a domain alias. */
 const void *requested=c->host?z3_widget_icon(c->host,id,c->power||c->online):NULL;
 if(requested)return requested;
 static const char *const assets[]={"z3_bulb_accent_26","z3_camera_accent_26","z3_curtain_accent_26","z3_fan_accent_26","z3_snow_accent_26","z3_plug_accent_26","z3_temp_accent_26","z3_motion_accent_26","z3_lock_accent_24","z3_air_accent_26","z3_scene_accent_26","z3_home_accent_26","z3_clock_accent_21","z3_cloud_accent_26","z3_sun_accent_21","z3_particles_accent_21","z3_humidity_accent_21"};
 static const struct{const char *key,*asset;} aliases[]={
 {"light","z3_bulb_accent_26"},{"bulb","z3_bulb_accent_26"},{"blinds","z3_curtain_accent_26"},{"cover","z3_curtain_accent_26"},{"curtain","z3_curtain_accent_26"},
 {"climate","z3_snow_accent_26"},{"fan","z3_fan_accent_26"},{"switch","z3_plug_accent_26"},{"input_boolean","z3_plug_accent_26"},{"number","z3_temp_accent_26"},{"input_number","z3_temp_accent_26"},
 {"sensor","z3_temp_accent_26"},{"thermometer","z3_temp_accent_26"},{"binary_sensor","z3_motion_accent_26"},{"lock","z3_lock_accent_24"},{"humidifier","z3_air_accent_26"},
 {"clock","z3_clock_accent_21"},{"weather","z3_cloud_accent_26"},{"home","z3_home_accent_26"},{"sun","z3_sun_accent_21"}
 };
 for(size_t i=0;i<sizeof aliases/sizeof aliases[0];i++)if(!strcmp(aliases[i].key,id)){id=aliases[i].asset;break;}
 const char *key=NULL;
 for(size_t i=0;i<sizeof assets/sizeof assets[0];i++)if(!strcmp(assets[i],id)){key=assets[i];break;}
 if(!key)for(size_t i=0;i<sizeof aliases/sizeof aliases[0];i++)if(!strcmp(aliases[i].key,c->domain)){key=aliases[i].asset;break;}
 /* Public SDK host visual resource lookup; accepts semantic IDs and the
  * legacy generated asset names used by the card templates. */
 return c->host?z3_widget_icon(c->host,key?key:"z3_home_accent_26",c->power||c->online):NULL;
}
/* Original ZERO3 clock_card_build presentation: centred time, date at the
 * bottom, no entity header or decorative icon. Keep SDK data ownership. */
static void clock_layout(card *c){
 if(strcmp(c->domain,"clock")||!c->root)return;
 int width=lv_obj_get_content_width(c->root),height=lv_obj_get_content_height(c->root);
 if(width<=0||height<=0)return;
 int pad=height>=140?17:height>=112?12:8;
 const lv_font_t *large=card_font_opt(c,height>=140?62:26,1);
 const lv_font_t *date=card_font_opt(c,13,0);
 const lv_font_t *date_font=date?date:card_font(c,14,0);
 const lv_font_t *font=large?large:card_font(c,24,1);
 const lv_font_t *small=card_font(c,12,0);
 for(size_t i=0;i<c->count;i++){
  lv_obj_t *o=lv_obj_find_by_name(c->root,c->meta[i].id);if(!o)continue;
  bool value=!strcmp(c->meta[i].id,"value"),is_date=!strcmp(c->meta[i].id,"status");
  lv_obj_set_hidden(o,!value&&!is_date);if(!value&&!is_date)continue;
  const lv_font_t *f=value?font:height>=112?date_font:small;
  lv_obj_set_style_text_font(o,f,0);lv_obj_set_style_text_align(o,LV_TEXT_ALIGN_CENTER,0);
  lv_obj_set_size(o,width-2*pad,f->line_height+4);
  int y=value?pad+(height-2*pad-date_font->line_height-10-font->line_height)/2:height-pad-f->line_height+4;
  lv_obj_set_pos(o,pad,y<0?0:y);
 }
}
static void clock_size(lv_event_t *e){clock_layout(lv_event_get_user_data(e));}
static void card_detail_click(void *u){card *c=u;if(c&&c->host)z3_widget_request_detail(c->host);}
static void rebuild(card *c,const z3_resource *r,unsigned caps,bool dual){
 color_close(c);
 if(c->root)lv_obj_delete(c->root);
 c->view=NULL;
 c->captions_done=false; /* fresh subtree: caption scan must run again */
 c->root=lv_obj_create(c->outer);
 lv_obj_set_size(c->root,LV_PCT(100),LV_PCT(100));
 lv_obj_set_style_pad_all(c->root,0,0);
 lv_obj_set_scrollable(c->root,false);
 const z3_theme_palette_t *palette=z3_theme_current();
 lv_obj_set_style_radius(c->root,palette->card_radius,0);
 /* bg_alpha 0 = fully transparent card (host detail dialog embeds it): drop
  * the border too so the dialog panel is the single visible card layer. */
 lv_obj_set_style_border_width(c->root,c->bg_alpha==0?0:1,0);
 lv_obj_set_style_border_color(c->root,lv_color_hex(palette->border),0);
 lv_obj_set_style_bg_color(c->root,lv_color_hex(palette->card),0);
 z3_free_card_t *m=malloc(sizeof *m);if(!m)return;memset(m,0,sizeof *m);memcpy(m,c->header,sizeof c->header);memcpy((unsigned char *)m+offsetof(z3_free_card_t,name_color),c->style,sizeof c->style);m->count=0;m->is_on=boolean(r,"power")||!strcmp(c->domain,"cover")||(!z3_resource_field(r,"power")&&(!strcmp(c->domain,"climate")||!strcmp(c->domain,"light")));
 for(size_t i=0;i<c->count;i++){if(control(c->elements[i].type)&&!(caps&(1u<<i)))continue;size_t j=m->count++;m->elements[j]=c->elements[i];m->meta[j]=c->meta[i];m->elements[j].id=m->meta[j].id;if(m->elements[j].type==HA_FL_SEGMENTED)m->meta[j].option_count=0;
 if(color_control(c,m->meta[j].id)&&m->elements[j].type==HA_FL_BUTTON)snprintf(m->meta[j].text,sizeof m->meta[j].text,"%s",z3_tr(c->i18n,"plugin.entity-ui.caption.hue","颜色"));
 if(dual&&!strcmp(m->meta[j].id,"target")&&m->elements[j].type==HA_FL_STEPPER){
  size_t k=m->count++;m->elements[k]=m->elements[j];m->meta[k]=m->meta[j];
  strcpy(m->meta[j].id,"target_low");strcpy(m->meta[k].id,"target_high");m->elements[k].id=m->meta[k].id;
  strcpy(m->meta[j].text,"--");strcpy(m->meta[k].text,"--");
  /* The dock renderer gives these two independent rows. Saved JSON is untouched. */
 }}
 /* No entity id is sent to old protocol; the host owns the binding. */
 m->entity_id[0]=0;c->view=z3_free_card_mount(c->root,m,fire,asset,c,c->i18n,c->host);free(m);if(!strcmp(c->domain,"clock"))lv_obj_add_event_cb(c->root,clock_size,LV_EVENT_SIZE_CHANGED,c);c->caps=caps;c->dual=dual;if(c->view){z3_free_card_set_active(c->view,c->visible);if(c->background_path[0])z3_free_card_set_bg_image(c->view,c->background_path);z3_free_card_set_bg_click(c->view,card_detail_click,c);}
}
static void slider(card *c,const z3_resource *r,const char *id,const char *key){
 lv_obj_t *o=lv_obj_find_by_name(c->root,id);if(!o||!lv_obj_check_type(o,&lv_slider_class))return;
 const char *a=action_for(id,c->domain);const z3_action_spec *s=a?z3_resource_action(r,a):NULL;
 if(!s||!s->has_range||s->min<INT_MIN||s->max>INT_MAX||s->min>=s->max){lv_obj_add_state(o,LV_STATE_DISABLED);return;}
 lv_slider_set_range(o,(int)s->min,(int)s->max);double n=num(r,key,NAN);bool valid=isfinite(n)&&n>=s->min&&n<=s->max;
 z3_free_card_set_reported_value(c->view,id,valid?(int)n:(int)s->min,valid);
}
static void enum_sync(card *c,const z3_resource *r,const char *id,const char *key){
 int slot=option_slot(id);const char *a=action_for(id,c->domain);const z3_action_spec *s=a?z3_resource_action(r,a):NULL;const char *labels[8];int count=0,selected=-1;c->counts[slot]=0;if(s){for(size_t i=0;i<r->choice_count;i++){const z3_choice *o=&r->choices[i];if(o->action_index!=(size_t)(s-r->actions)||!o->enabled)continue;if(count==8){count=0;selected=-1;break;}strcpy(c->options[slot][count].value,o->value);const char *raw=o->label[0]?o->label:strlen(o->value)<sizeof c->options[slot][count].label?o->value:z3_tr(c->i18n,"plugin.entity-ui.card.unnamed_option","未命名选项");snprintf(c->options[slot][count].label,sizeof c->options[slot][count].label,"%.*s",(int)sizeof c->options[slot][count].label-1,raw);char locale_key[96];snprintf(locale_key,sizeof locale_key,"plugin.entity-ui.status.%s",o->value);labels[count]=(!strcmp(c->domain,"climate")?z3_tr(c->i18n,locale_key,c->options[slot][count].label):c->options[slot][count].label);if(!strcmp(str(r,key),o->value))selected=count;count++;}}
 c->counts[slot]=count;z3_free_card_set_options(c->view,id,labels,count,selected);
}
/* The original renderer creates captions immediately after their named control.
 * Restrict lookup to that sibling, and require its exact built-in caption; do
 * not translate title/status/user text by scanning arbitrary labels. This is a
 * version-specific compatibility adapter, not a public LVGL caption API. */
static void localize_captions(card *c){
 if(!c->i18n||!c->root)return;
 static const struct {const char *id,*raw,*key;} a[]={
 {"brightness","亮度","plugin.entity-ui.caption.brightness"},{"color_temp","色温","plugin.entity-ui.caption.color_temp"},{"hue","颜色","plugin.entity-ui.caption.hue"},{"saturation","饱和度","plugin.entity-ui.caption.saturation"},{"fan_percent","风速","plugin.entity-ui.caption.fan_speed"},{"mode","模式","plugin.entity-ui.caption.mode"},{"fan_mode","风速","plugin.entity-ui.caption.fan_speed"}};
 for(size_t j=0;j<sizeof a/sizeof a[0];j++){lv_obj_t *o=lv_obj_find_by_name(c->root,a[j].id);if(!o)continue;lv_obj_t *p=lv_obj_get_parent(o);int32_t next=lv_obj_get_index(o)+1;if(next<0||(uint32_t)next>=lv_obj_get_child_count(p))continue;lv_obj_t *l=lv_obj_get_child(p,next);if(lv_obj_check_type(l,&lv_label_class)&&!strcmp(lv_label_get_text(l),a[j].raw)){lv_label_set_text(l,z3_tr(c->i18n,a[j].key,a[j].raw));}}
}
/* Render the two separate labels expected by the FreeLayout header. */
static void update_header(card *c,const z3_resource *r){
 const char *title=(const char *)c->header+offsetof(z3_free_card_t,name);
 if(!*title && r)title=r->name;
 if(c->hide_name){z3_free_card_set_text(c->view,"title","");return;}
 if(!c->standard_header||strchr(title,'\n')||!strcmp(c->domain,"weather")||!strcmp(c->domain,"clock")){
  z3_free_card_set_text(c->view,"title",title);
  return;
 }
 const char *type=c->domain;
#define Z3_FREELAYOUT_FACTORY(n,t,i,category,k) if(!strcmp(c->domain,#n))type=z3_tr(c->i18n,"plugin.entity-ui.domain." #n,t);
#include "freelayout_factories.def"
#undef Z3_FREELAYOUT_FACTORY
 const char *area=r?str(r,"area_name"):"";
 if(!*area && r)area=str(r,"area");
 if(!strcmp(area,"None")||!strcmp(area,"null")||!strcmp(area,"__none__")||strlen(area)>96)area="";
 char header[256];
 snprintf(header,sizeof header,"%s\n%s%s%s",title,area,*area?" · ":"",type);
 z3_free_card_set_text(c->view,"title",header);
}

/* Text-element templates: {{state}}, {{state_text}}, {{name}}, {{entity_id}},
 * {{domain}}, {{unit}}, any resource field key ({{value}}, {{brightness}}, …)
 * and HA-style aliases ({{attributes.brightness}}, {{attributes.temperature}},
 * {{attributes.unit_of_measurement}}, {{attributes.friendly_name}}, …).
 * attributes_json is parsed once per distinct resource buffer and the doc
 * lives on the card (freed in destroy), not per tick. */
static void attr_cache_sync(card *c,const z3_resource *r){
 const z3_value *v=z3_resource_field(r,"attributes_json");
 const char *src=v&&v->kind==Z3_V_STRING&&v->as.text[0]?v->as.text:NULL;
 size_t len=src?strlen(src):0;
 if(c->attr_doc&&c->attr_src==src&&c->attr_len==len)return;
 if(c->attr_doc)yyjson_doc_free(c->attr_doc);
 c->attr_doc=src?yyjson_read(src,len,0):NULL;
 c->attr_root=c->attr_doc?yyjson_doc_get_root(c->attr_doc):NULL;
 c->attr_src=src;c->attr_len=len;
}
static int template_field(card *c,const z3_resource *r,const char *expr,char *out,size_t cap){
 out[0]=0;
 while(*expr==' ')expr++;
 size_t n=strlen(expr);while(n&&expr[n-1]==' ')n--;
 char keybuf[96];
 if(!n||n>=sizeof keybuf)return 0;
 memcpy(keybuf,expr,n);keybuf[n]=0;
 const char *k=keybuf;
 if(!strcmp(k,"name")||!strcmp(k,"friendly_name")||!strcmp(k,"attributes.friendly_name")){snprintf(out,cap,"%s",r->name);return 1;}
 if(!strcmp(k,"entity_id")||!strcmp(k,"id")){snprintf(out,cap,"%s",r->id);return 1;}
 if(!strcmp(k,"domain")||!strcmp(k,"type")){snprintf(out,cap,"%s",r->type);return 1;}
 if(!strcmp(k,"state")||!strcmp(k,"attributes.state")){
  const char *raw=str(r,"state_text");
  if(!strcmp(raw,"unavailable"))snprintf(out,cap,"%s",z3_tr(c->i18n,"zero3.status.offline","离线"));
  else if(!strcmp(raw,"unknown"))snprintf(out,cap,"%s",z3_tr(c->i18n,"zero3.status.unknown","未知"));
  else snprintf(out,cap,"%s",display_state(c,raw));
  return 1;
 }
 if(!strcmp(k,"state_text")){snprintf(out,cap,"%s",str(r,"state_text"));return 1;}
 if(!strncmp(k,"attributes.",11))k+=11;
 const char *attr_key=k;
 const char *mapped=NULL;
 if(!strcmp(k,"friendly_name")){snprintf(out,cap,"%s",r->name);return 1;}
 if(!strcmp(k,"unit_of_measurement"))mapped="unit";
 else if(!strcmp(k,"color_temp")||!strcmp(k,"color_temp_kelvin"))mapped="color_temperature";
 else if(!strcmp(k,"current_position"))mapped="position";
 else if(!strcmp(k,"percentage"))mapped="fan_percent";
 else if(!strcmp(k,"volume_level"))mapped="volume";
 else if(!strcmp(k,"preset_mode"))mapped="fan_preset";
 else if(!strcmp(k,"fan_mode"))mapped="hvac_fan";
 else if(!strcmp(k,"temperature"))mapped=z3_resource_field(r,"target_temperature")?"target_temperature":"temperature";
 else if(!strcmp(k,"humidity"))mapped=z3_resource_field(r,"humidity")?"humidity":"target_humidity";
 if(mapped)k=mapped;
 const z3_value *v=z3_resource_field(r,k);
 if(!v){
  if(!strcmp(k,"unit")||!strcmp(k,"area_name"))return 1;
  yyjson_val *av=c->attr_root?yyjson_obj_get(c->attr_root,attr_key):NULL;
  if(!av)return 0;
  if(yyjson_is_bool(av))snprintf(out,cap,"%s",display_state(c,yyjson_get_bool(av)?"on":"off"));
  else if(yyjson_is_int(av))snprintf(out,cap,"%lld",(long long)yyjson_get_sint(av));
  else if(yyjson_is_uint(av))snprintf(out,cap,"%llu",(unsigned long long)yyjson_get_uint(av));
  else if(yyjson_is_real(av))snprintf(out,cap,"%.8g",yyjson_get_real(av));
  else if(yyjson_is_str(av))snprintf(out,cap,"%.*s",(int)yyjson_get_len(av),yyjson_get_str(av));
  else return 0;
  return 1;
 }
 switch(v->kind){
 case Z3_V_STRING:snprintf(out,cap,"%s",v->as.text);break;
 case Z3_V_BOOL:snprintf(out,cap,"%s",display_state(c,v->as.b?"on":"off"));break;
 case Z3_V_INT:snprintf(out,cap,"%lld",(long long)v->as.i);break;
 case Z3_V_REAL:snprintf(out,cap,"%.8g",v->as.real);break;
 default:snprintf(out,cap,"--");break;
 }
 return 1;
}
static void render_text_templates(card *c,const z3_resource *r){
 if(!c||!c->view||!r)return;
 attr_cache_sync(c,r);
 for(size_t i=0;i<c->count;i++){
  if(c->elements[i].type!=HA_FL_TEXT)continue;
  const char *tpl=c->meta[i].text;
  if(!tpl[0]||!strstr(tpl,"{{"))continue;
  char out[256];size_t o=0;const char *p=tpl;
  while(*p&&o+1<sizeof out){
   if(p[0]=='{'&&p[1]=='{'){
    const char *end=strstr(p+2,"}}");
    size_t elen=end?(size_t)(end-(p+2)):0;
    if(end&&elen<96){
     char expr[96];
     memcpy(expr,p+2,elen);expr[elen]=0;
     char val[160];int ok=template_field(c,r,expr,val,sizeof val);
     const char *ins=ok?val:"--";size_t ilen=strlen(ins);
     if(ilen>sizeof out-1-o)ilen=sizeof out-1-o;
     memcpy(out+o,ins,ilen);o+=ilen;p=end+2;continue;
    }
   }
   out[o++]=*p++;
  }
  out[o]=0;
  z3_free_card_set_text(c->view,c->meta[i].id,out);
 }
}
extern z3_i18n *z3_ui_host_i18n(void) __attribute__((weak));
static void update(void *ptr,const z3_resource *r){card *c=ptr;c->online=r&&(r->quality==Z3_VALID||(!strcmp(c->domain,"weather")&&r->quality==Z3_STALE));
 /* Locale switches swap the host i18n instance: re-run the one-shot caption
  * localization instead of rescanning the subtree on every tick. */
 z3_i18n *cur=z3_ui_host_i18n?z3_ui_host_i18n():NULL;
 if(cur!=c->i18n){c->i18n=cur;c->captions_done=false;}
 color_sync(c,r);
 unsigned caps=0;bool dual=c->dual;if(c->online){
  int dock=0;memcpy(&dock,c->header+offsetof(z3_free_card_t,dock_controls),sizeof dock);
  dual=dock&&!strcmp(c->domain,"climate")&&!z3_resource_action(r,"set_temperature")&&z3_resource_action(r,"set_heating_temperature")&&z3_resource_action(r,"set_cooling_temperature");
  bool authored_target=false;for(size_t i=0;i<c->count;i++){if(!strcmp(c->meta[i].id,"target_low")||!strcmp(c->meta[i].id,"target_high"))dual=false;if(!strcmp(c->meta[i].id,"target")&&c->elements[i].type==HA_FL_STEPPER)authored_target=true;}dual=dual&&authored_target;
  for(size_t i=0;i<c->count;i++){const char *a=action_for(c->meta[i].id,c->domain);if((a&&z3_resource_action(r,a))||(color_control(c,c->meta[i].id)&&c->elements[i].type==HA_FL_BUTTON&&c->color_modes)||(dual&&!strcmp(c->meta[i].id,"target")&&c->elements[i].type==HA_FL_STEPPER))caps|=1u<<i;}
 }else caps=c->caps;
 if(!c->view||caps!=c->caps||dual!=c->dual)rebuild(c,r,caps,dual);
 if(!c->view)return;
 if(!c->captions_done){localize_captions(c);c->captions_done=true;}
 update_header(c,r);
 render_text_templates(c,r);
 z3_free_card_set_available(c->view,c->online);if(!c->online){/* zero3.status.unknown is platform-shared: the camera widget queries the same key. */z3_free_card_set_text(c->view,"status",z3_tr(c->i18n,"zero3.status.unknown","离线 / 未知"));z3_free_card_set_text(c->view,"value","--");z3_free_card_set_text(c->view,"reading","--");z3_free_card_set_text(c->view,"power_reading","--");for(int i=0;i<3;i++)z3_free_card_set_text(c->view,temperature_ids[i],"--");z3_free_card_set_text(c->view,"current_temperature","--");return;}
 if(!strcmp(c->domain,"cover")){z3_free_card_set_text(c->view,"open",z3_tr(c->i18n,"plugin.entity-ui.button.open","打开"));z3_free_card_set_text(c->view,"close",z3_tr(c->i18n,"plugin.entity-ui.button.close","关闭"));z3_free_card_set_text(c->view,"stop",z3_tr(c->i18n,"plugin.entity-ui.button.stop","停止"));}
 c->power=boolean(r,"power");c->oscillating=boolean(r,"oscillating");z3_free_card_set_power(c->view,!strcmp(c->domain,"cover")||c->power||(!z3_resource_field(r,"power")&&(!strcmp(c->domain,"climate")||!strcmp(c->domain,"light"))));
 char status_text[160];
 if(r->quality==Z3_STALE)snprintf(status_text,sizeof status_text,"%s",z3_tr(c->i18n,"plugin.entity-ui.weather.stale","数据过期"));
 else snprintf(status_text,sizeof status_text,"%s",display_state(c,str(r,"state_text")));
 z3_free_card_set_text(c->view,"status",status_text);
 if(strcmp(c->domain,"light")&&strcmp(c->domain,"climate")&&strcmp(c->domain,"fan")&&strcmp(c->domain,"cover")){
  char buf[320];const char *raw=str(r,"state_text"),*unit=str(r,"unit");
  const char *value=display_state(c,raw);double n=num(r,"value",NAN);if(!strcmp(c->domain,"water_heater"))n=num(r,"temperature",NAN);if(!strcmp(c->domain,"humidifier"))n=num(r,"target_humidity",NAN);
  if(!strcmp(c->domain,"sensor")||!strcmp(c->domain,"binary_sensor")||!strcmp(c->domain,"number")||!strcmp(c->domain,"input_number")){
   /* Preserve reported precision. Do not repeat the reading in the status row. */
   if(*raw)snprintf(buf,sizeof buf,"%s%s",value,isfinite(n)?unit:"");
   else if(isfinite(n))snprintf(buf,sizeof buf,"%.8g%s",n,unit);
   else strcpy(buf,"--");
   if(*value)z3_free_card_set_text(c->view,"status","");
  }else if(!strcmp(c->domain,"media_player")){
   const char *content=str(r,"media_title");
   if(!*content)content=str(r,"media_source");
   if(!*content)content=str(r,"source");
   snprintf(buf,sizeof buf,"%s",content);
   if(*content&&!strcmp(content,value))z3_free_card_set_text(c->view,"status","");
  }else if(isfinite(n))snprintf(buf,sizeof buf,"%.8g%s%s",n,*unit?" ":"",unit);
  else snprintf(buf,sizeof buf,"%s%s%s",value,*unit?" ":"",unit);
  /* Keep the reading/value row once: when it repeats the status text (or the
   * same number with different precision, e.g. 97 vs 97.0), clear status. */
  int dupe=status_text[0]&&buf[0]&&strcmp(buf,"--")&&!strcmp(buf,status_text);
  if(!dupe&&status_text[0]&&buf[0]&&strcmp(buf,"--")&&isfinite(n)){
   char *end=NULL;double sv=strtod(status_text,&end);
   if(end!=status_text&&fabs(sv-n)<=1e-9*(fabs(n)>1?fabs(n):1))dupe=1;
  }
  if(dupe)z3_free_card_set_text(c->view,"status","");
  z3_free_card_set_text(c->view,"value",buf);z3_free_card_set_text(c->view,"reading",buf);
  /* No fabricated power measurement. */
  z3_free_card_set_text(c->view,"power_reading","--");
 }
 if(!strcmp(c->domain,"light")){slider(c,r,"brightness","brightness");slider(c,r,"color_temp","color_temperature");slider(c,r,"hue","hue");slider(c,r,"saturation","saturation");}
 if(!strcmp(c->domain,"clock")){z3_free_card_set_text(c->view,"status",str(r,"date"));clock_layout(c);}
 if(!strcmp(c->domain,"number"))slider(c,r,"number_value","value");
 if(!strcmp(c->domain,"cover")){slider(c,r,"position","position");double n=num(r,"position",NAN);if(isfinite(n)&&n>=0&&n<=100)z3_free_card_set_value(c->view,"visual",(int)n);}
 if(!strcmp(c->domain,"climate")){
  for(int i=0;i<3;i++){
   const z3_action_spec *a=z3_resource_action(r,action_for(temperature_ids[i],c->domain));
   double n=num(r,temperature_fields[i],NAN),step=num(r,temperature_steps[i],NAN);
   c->temperatures[i].value=n;c->temperatures[i].step=step;c->temperatures[i].lo=a?a->min:0;c->temperatures[i].hi=a?a->max:0;
   c->temperatures[i].known=a&&a->argument==Z3_V_REAL&&a->has_range&&isfinite(n)&&isfinite(step)&&step>0&&n>=a->min&&n<=a->max;
   char text[64],reading[24];if(isfinite(n))snprintf(reading,sizeof reading,"%.*f°C",isfinite(step)&&step<0.1?2:1,n);else strcpy(reading,"--");
   if(i)snprintf(text,sizeof text,"%s %s",i==1?z3_tr(c->i18n,"plugin.entity-ui.caption.heating","制热"):z3_tr(c->i18n,"plugin.entity-ui.caption.cooling","制冷"),reading);else snprintf(text,sizeof text,"%s",reading);
   z3_free_card_set_text(c->view,temperature_ids[i],text);
  }
  char text[64];double t=num(r,"current_temperature",NAN);if(isfinite(t))snprintf(text,sizeof text,"%.1f°C",t);else strcpy(text,"--");z3_free_card_set_text(c->view,"current_temperature",text);
  if(c->dual){char status[96];snprintf(status,sizeof status,"%s · %s",display_state(c,str(r,"hvac_mode")),text);z3_free_card_set_text(c->view,"status",status);}
  enum_sync(c,r,"mode","hvac_mode");enum_sync(c,r,"fan_mode","hvac_fan");
 }
 if(!strcmp(c->domain,"fan")){slider(c,r,"fan_percent","fan_percent");c->fan_step=(int)num(r,"fan_step",0);c->fan_count=0;int pct=(int)num(r,"fan_percent",0);char text[8][12];const char *labels[8];int selected=-1;if(c->fan_step>0&&c->fan_step<=100){int n=(100+c->fan_step/2)/c->fan_step;if(n>=1&&n<=6){c->fan_count=n;for(int i=0;i<n;i++){int p=(i+1)*c->fan_step;if(i+1==n||p>100)p=100;snprintf(text[i],sizeof text[i],"%d%s",i+1,z3_tr(c->i18n,"plugin.entity-ui.fan.level","档"));labels[i]=text[i];if(pct==p)selected=i;}}}z3_free_card_set_options(c->view,"speed",labels,c->fan_count,selected);z3_free_card_set_text(c->view,"oscillating",c->oscillating?z3_tr(c->i18n,"plugin.entity-ui.osc.on","摇头开"):z3_tr(c->i18n,"plugin.entity-ui.osc.off","摇头关"));z3_free_card_set_value(c->view,"visual",pct);enum_sync(c,r,"preset","fan_preset");}
}
extern z3_i18n *z3_ui_host_i18n(void) __attribute__((weak));
static z3_i18n *current_i18n(void){
 if(z3_ui_host_i18n)return z3_ui_host_i18n();
 return NULL;
}
static const char *json_text(yyjson_val *o,const char *key){
 return o&&yyjson_is_obj(o)?yyjson_get_str(yyjson_obj_get(o,key)):NULL;
}
static void read_color(yyjson_val *options,const char *key,char out[16]){
 const char *s=json_text(options,key);
 if(s&&s[0]=='#'&&strlen(s)==7&&strspn(s+1,"0123456789abcdefABCDEF")==6)
  memcpy(out,s,8);
}
static int create_common(z3_widget *w,void *p,void **out,const char *domain){
 lv_obj_t *parent=p;
 if(!parent)return Z3_INVALID;
 const char *json=NULL;size_t json_len=0;
 if(!z3_widget_instance_config(w,&json,&json_len)){if(!json)json_len=0;}else{json=NULL;json_len=0;}
 yyjson_doc *doc=(json&&json_len)?yyjson_read(json,json_len,0):NULL;
 yyjson_val *root=doc?yyjson_doc_get_root(doc):NULL;
 if(root&&!yyjson_is_obj(root)){yyjson_doc_free(doc);return Z3_INVALID;}
 const char *cfg_domain=json_text(root,"domain");
 if(cfg_domain&&strcmp(cfg_domain,domain)){yyjson_doc_free(doc);return Z3_INVALID;}
 const char *entity_id=json_text(root,"entity_id");
 const char *caption=json_text(root,"caption");
 const char *icon=json_text(root,"icon");
 const char *background=json_text(root,"background_path");
 const char *tpl_override=json_text(root,"template");
 const char *tpl=(tpl_override&&*tpl_override)?tpl_override:z3_entity_card_template(domain);
 if(!tpl){yyjson_doc_free(doc);return Z3_NOT_FOUND;}
 z3_free_card_t *spec=calloc(1,sizeof *spec);
 if(!spec){yyjson_doc_free(doc);return Z3_FAILED;}
 char err[128]="";
 if(z3_free_card_parse(tpl,strlen(tpl),domain,spec,err,sizeof err)){free(spec);yyjson_doc_free(doc);return Z3_INVALID;}
 if(caption&&*caption){snprintf(spec->name,sizeof spec->name,"%.*s",(int)sizeof spec->name-1,caption);}
 else if(!tpl_override)spec->name[0]=0; /* Built-in template names describe domains, not devices. */
 if(entity_id&&*entity_id){snprintf(spec->entity_id,sizeof spec->entity_id,"%.*s",(int)sizeof spec->entity_id-1,entity_id);}
 if(icon&&*icon&&z3_widget_icon(w,icon,true)){snprintf(spec->icon,sizeof spec->icon,"%.*s",(int)sizeof spec->icon-1,icon);}
 if(spec->count>32){free(spec);yyjson_doc_free(doc);return Z3_INVALID;}
 card *c=calloc(1,sizeof *c);
 if(!c){free(spec);yyjson_doc_free(doc);return Z3_FAILED;}
 c->host=w;c->count=spec->count;
 c->standard_header=spec->standard_header;
 yyjson_val *options=yyjson_obj_get(root,"options");
 yyjson_val *show=yyjson_obj_get(options,"show_name");
 c->hide_name=yyjson_is_false(show)||(yyjson_is_uint(show)&&!yyjson_get_uint(show));
 yyjson_val *alpha=yyjson_obj_get(options,"bg_alpha");
 spec->bg_alpha=yyjson_is_int(alpha)&&yyjson_get_sint(alpha)>=0&&yyjson_get_sint(alpha)<=100
                 ?(int)yyjson_get_sint(alpha):-1;
 read_color(options,"bg",spec->bg);
 read_color(options,"bg_off",spec->bg_off);
 read_color(options,"name_color",spec->name_color);
 read_color(options,"sub_color",spec->sub_color);
 read_color(options,"ctrl_color",spec->ctrl_color);
 read_color(options,"icon_color",spec->icon_color);
 if(background&&*background&&z3_copy_string(c->background_path,sizeof c->background_path,background)){free(spec);yyjson_doc_free(doc);free(c);return Z3_LIMIT;}
 memcpy(c->domain,spec->domain,sizeof c->domain);memcpy(c->header,spec,sizeof c->header);
 memcpy(c->style,(const unsigned char *)spec+offsetof(z3_free_card_t,name_color),sizeof c->style);
 c->bg_alpha=spec->bg_alpha;
 if(c->count){c->elements=calloc(c->count,sizeof *c->elements);c->meta=calloc(c->count,sizeof *c->meta);if(!c->elements||!c->meta){free(c->elements);free(c->meta);free(c);free(spec);yyjson_doc_free(doc);return Z3_FAILED;}memcpy(c->elements,spec->elements,c->count*sizeof *c->elements);memcpy(c->meta,spec->meta,c->count*sizeof *c->meta);for(size_t i=0;i<c->count;i++)c->elements[i].id=c->meta[i].id;}
 c->i18n=current_i18n();z3_entity_ui_i18n_set(c->i18n);c->visible=true;
 c->outer=lv_obj_create(parent);if(spec->entity_id[0])lv_obj_set_name(c->outer,spec->entity_id);
 lv_obj_set_scrollable(c->outer,false);lv_obj_set_style_pad_all(c->outer,0,0);lv_obj_set_style_bg_opa(c->outer,LV_OPA_TRANSP,0);lv_obj_set_style_border_width(c->outer,0,0);lv_obj_set_size(c->outer,LV_PCT(100),LV_PCT(100));
 free(spec);yyjson_doc_free(doc);*out=c;return Z3_OK;
}
#define Z3_FREELAYOUT_FACTORY(n,t,i,c,k) static int create_##n(z3_widget *w,void *p,void **out){return create_common(w,p,out,#n);}
#include "freelayout_factories.def"
#undef Z3_FREELAYOUT_FACTORY
static void resize(void *p,const z3_rect *r){card *c=p;lv_obj_set_pos(c->outer,r->x,r->y);lv_obj_set_size(c->outer,r->width,r->height);lv_obj_update_layout(c->outer);if(c->view){z3_free_card_force_reflow(c->view);clock_layout(c);}}
static void theme(void *p,const z3_theme *t){card *c=p;color_close(c);apply_public_theme(t);c->captions_done=false;if(c->view){z3_free_card_refresh_theme(c->view);lv_obj_set_style_border_color(c->root,lv_color_hex(z3_theme_current()->border),0);lv_obj_set_style_radius(c->root,z3_theme_current()->card_radius,0);}}
static void visible(void *p,bool v){card *c=p;if(!v)color_close(c);c->visible=v;lv_obj_set_hidden(c->outer,!v);if(c->view)z3_free_card_set_active(c->view,v);}
static void destroy(void *p){card *c=p;color_close(c);if(c->hint_timer)lv_timer_delete(c->hint_timer);if(c->attr_doc)yyjson_doc_free(c->attr_doc);lv_obj_delete(c->outer);free(c->elements);free(c->meta);free(c);}
static const z3_widget_factory z3_factories[]={
#define Z3_FREELAYOUT_FACTORY(n,t,i,c,k) {Z3_SDK_V2,"smarthome." #n,"lvgl9",#n,NULL,create_##n,resize,update,theme,visible,destroy},
#include "freelayout_factories.def"
#undef Z3_FREELAYOUT_FACTORY
};
_Static_assert(sizeof z3_factories/sizeof z3_factories[0]==Z3_ENTITY_CARD_FACTORY_COUNT,"entity card factory count mismatch");
/* Status-strip region widgets (M2) share the enumeration so both the signed
 * module entry and the built-in fallback register them. */
size_t z3_statusbar_factory_count(void);
const z3_widget_factory *z3_statusbar_factory_at(size_t ordinal);
size_t z3_cards_factory_count(void){return sizeof z3_factories/sizeof z3_factories[0]+z3_statusbar_factory_count();}
const z3_widget_factory *z3_cards_factory_at(size_t ordinal){
 size_t cards=sizeof z3_factories/sizeof z3_factories[0];
 if(ordinal<cards)return &z3_factories[ordinal];
 return z3_statusbar_factory_at(ordinal-cards);
}
#ifndef Z3_FREELAYOUT_DYNAMIC_MODULE
int z3_cards_register(z3_widget_registry *r){
 if(!r)return Z3_INVALID;
 for(size_t i=0;i<z3_cards_factory_count();i++){
  int rc=z3_widgets_register(r,z3_cards_factory_at(i));if(rc)return rc;
 }
 return z3_freelayout_annotate_catalog(r);
}

bool z3_card_supported(const char *d){return z3_free_domain_supported(d);}
#endif

#include "free_card_adapter.h"
#include "ui_editor_v11_gen.h"
#include "z3_theme_palette.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#ifdef Z3_TEST_DYNAMIC_MODULE
#include "z3/ui_factory_plugin.h"
#include <dlfcn.h>
#endif
#define C(x) do{if(!(x)){fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
lv_font_t *z3_px11,*z3_px12,*z3_px14,*z3_px18,*z3_px24,*z3_px34,*z3_bold24;
const void *z3_power_text_23;
unsigned long long ic_flight_mono_ms(void){return 0;}
void ic_flight_event(const char *fmt,...){(void)fmt;}
static unsigned char pixels[1024*32*4];
static void flush(lv_display_t *d,const lv_area_t *a,uint8_t *p){(void)a;(void)p;lv_display_flush_ready(d);}
static z3_resource resource;static int calls;static char last[64];static z3_value arg;
static int snapshot(void *ctx,const char *id,z3_resource *r){(void)ctx;C(!strcmp(id,resource.id));*r=resource;return Z3_OK;}
static int invoke(void *ctx,const char *id,const char *a,const z3_value *v,uint64_t *t){(void)ctx;C(!strcmp(id,resource.id));C(!z3_resource_validate_argument(&resource,a,v));strcpy(last,a);arg=*v;*t=++calls;return Z3_OK;}
static int invoke_at(void *ctx,const char *id,const char *act,const z3_value *v,uint64_t rev,uint64_t *ticket){C(rev==resource.revision);return invoke(ctx,id,act,v,ticket);}
static const void *t_font(void *ctx,z3_widget_font_role role,unsigned px){
 (void)ctx;if(role==Z3_WIDGET_FONT_EMPHASIS)return px>=60?z3_px34:px>=20?z3_bold24:z3_px18;
 if(px>=34)return z3_px34;if(px>=24)return z3_px24;if(px>=16)return z3_px18;if(px>=12)return z3_px14;return z3_px11;
}
static const void *t_icon(void *ctx,const char *id,int active){(void)ctx;(void)active;return !strcmp(id,"z3_power_text_23")?z3_power_text_23:NULL;}
static void f(const char *key,double v){z3_field *p=&resource.fields[resource.field_count++];strcpy(p->key,key);p->value=(z3_value){.kind=Z3_V_REAL,.as.real=v};}
static void a(const char *key,z3_value_kind kind,double lo,double hi){z3_action_spec *p=&resource.actions[resource.action_count++];strcpy(p->name,key);p->argument=kind;p->has_range=true;p->min=lo;p->max=hi;}
static void init(const char *type){memset(&resource,0,sizeof resource);strcpy(resource.type,type);strcpy(resource.id,"test.device");strcpy(resource.name,"Test");resource.quality=Z3_VALID;resource.revision=1;}
static lv_obj_t *find(lv_obj_t *root,const char *id){lv_obj_t *o=lv_obj_find_by_name(root,id);C(o);return o;}
static void click(lv_obj_t *o,int plus){lv_obj_t *b=lv_obj_get_child(o,plus?2:0);C(b&&lv_obj_check_type(b,&lv_button_class));lv_obj_send_event(b,LV_EVENT_CLICKED,NULL);}
static void press(lv_obj_t *o){lv_obj_send_event(o,LV_EVENT_CLICKED,NULL);}
static void select_mode(lv_obj_t *dialog,int mode){lv_obj_t *o=find(dialog,"z3_color_mode");lv_dropdown_set_selected(o,mode);lv_obj_send_event(o,LV_EVENT_VALUE_CHANGED,NULL);}
static void change(lv_obj_t *dialog,const char *channel,int value){lv_obj_t *o=find(dialog,channel);lv_slider_set_value(o,value,LV_ANIM_OFF);lv_obj_send_event(o,LV_EVENT_RELEASED,NULL);}
static uint16_t pack565(uint32_t c){
 return (uint16_t)((((c>>19)&31u)<<11)|(((c>>10)&63u)<<5)|((c>>3)&31u));
}
static void measure(lv_obj_t *root){lv_obj_update_layout(root);lv_refr_now(lv_display_get_default());}
static char *card_config(const char *domain,const char *entity,const char *tpl){
 size_t n=strlen(tpl),cap=n*2+strlen(domain)+strlen(entity)+128;
 char *out=malloc(cap);if(!out)exit(1);
 size_t p=0;p+=snprintf(out+p,cap-p,"{\"domain\":\"%s\",\"entity_id\":\"%s\",\"template\":\"",domain,entity);
 for(size_t i=0;i<n&&p+8<cap;i++){
  unsigned char ch=(unsigned char)tpl[i];
  if(ch=='"'||ch=='\\'){out[p++]='\\';out[p++]=(char)ch;}
  else if(ch=='\n'){out[p++]='\\';out[p++]='n';}
  else if(ch=='\r'){out[p++]='\\';out[p++]='r';}
  else if(ch=='\t'){out[p++]='\\';out[p++]='t';}
  else out[p++]=(char)ch;
 }
 snprintf(out+p,cap-p,"\"}");return out;
}
static z3_widget *mount(z3_widget_registry *reg,lv_obj_t *root,const char *domain,const char *entity,const z3_binding_api *api,const char *tpl){
 char *cfg=card_config(domain,entity,tpl);z3_widget *w=NULL;
 int rc;
 char comp[64];snprintf(comp,sizeof comp,"smarthome.%s",domain);
 rc=z3_widget_mount_ex(reg,comp,"lvgl9",entity,*api,root,cfg,strlen(cfg),&w);
 free(cfg);return rc?NULL:w;
}
int main(int argc,char **argv){
 lv_init();lv_display_t *d=lv_display_create(1024,600);C(d);lv_display_set_buffers(d,pixels,NULL,sizeof pixels,LV_DISPLAY_RENDER_MODE_PARTIAL);lv_display_set_flush_cb(d,flush);
 z3_px11=z3_px12=z3_px14=z3_px18=z3_px24=z3_px34=z3_bold24=(lv_font_t *)LV_FONT_DEFAULT;
 z3_theme_palette_t palette;C(!z3_theme_preset("light",&palette));z3_theme_install(&palette);
 lv_obj_t *root=lv_screen_active();z3_widget_registry *reg=z3_widgets_create(32);C(reg);
 z3_widget_visuals visuals={0,t_font,t_icon};C(!z3_widgets_set_visuals(reg,&visuals));
#ifdef Z3_TEST_DYNAMIC_MODULE
 C(argc==2);void *module=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);if(!module)fprintf(stderr,"dlopen: %s\n",dlerror());C(module);void *entry=dlsym(module,"z3_ui_factory_entry");C(entry);z3_ui_factory_entry_fn fn;memcpy(&fn,&entry,sizeof fn);const z3_ui_factory_plugin *desc=fn();C(desc&&desc->abi==Z3_UI_FACTORY_PLUGIN_ABI&&desc->factory_count==29&&!strcmp(desc->id,"entity-ui"));for(unsigned i=0;i<desc->factory_count;i++)C(!z3_widgets_register(reg,desc->factory_at(i)));
#else
 (void)argc;(void)argv;C(!z3_cards_register(reg));
#endif
 z3_free_card_t *model=calloc(1,sizeof *model);C(model);char err[128];
 const char *json="{\"domain\":\"climate\",\"cols\":20,\"rows\":20,\"layout\":{\"dockControls\":true,\"standardHeader\":true},\"elements\":[{\"id\":\"title\",\"type\":\"title\",\"x\":1,\"y\":1,\"w\":18,\"h\":2},{\"id\":\"status\",\"type\":\"status\",\"x\":1,\"y\":3,\"w\":18,\"h\":2},{\"id\":\"target\",\"type\":\"stepper\",\"x\":1,\"y\":7,\"w\":18,\"h\":4}]}";
 C(!z3_free_card_parse(json,strlen(json),"climate",model,err,sizeof err));init("climate");a("set_heating_temperature",Z3_V_REAL,7,30);a("set_cooling_temperature",Z3_V_REAL,16,32);f("target_temperature_low",21.5);f("heating_temperature_step",.5);f("target_temperature_high",27);f("cooling_temperature_step",1);f("current_temperature",24.5);
 z3_widget *w=NULL;z3_binding_api api={.snapshot=snapshot,.invoke=invoke};w=mount(reg,root,"climate",resource.id,&api,json);C(w);z3_widget_resize(w,&(z3_rect){0,0,400,280});measure(root);
 lv_obj_t *heat=find(root,"target_low"),*cool=find(root,"target_high");C(!lv_obj_has_flag(heat,LV_OBJ_FLAG_HIDDEN)&&!lv_obj_has_flag(cool,LV_OBJ_FLAG_HIDDEN));C(lv_obj_get_y(heat)+lv_obj_get_height(heat)<=lv_obj_get_y(cool));C(strstr(lv_label_get_text(find(root,"z3_heating_temperature")),"21.5"));C(strstr(lv_label_get_text(find(root,"z3_cooling_temperature")),"27.0"));
 click(heat,1);C(calls==1&&!strcmp(last,"set_heating_temperature")&&fabs(arg.as.real-22)<1e-8);click(cool,0);C(calls==2&&!strcmp(last,"set_cooling_temperature")&&fabs(arg.as.real-26)<1e-8);C(strstr(lv_label_get_text(find(root,"z3_heating_temperature")),"21.5"));
 resource.fields[1].value.as.real=0;C(!z3_widget_refresh(w));click(heat,1);C(calls==2);resource.fields[1].value.as.real=.5;
 z3_widget_resize(w,&(z3_rect){0,0,214,123});measure(root);C(lv_obj_has_flag(heat,LV_OBJ_FLAG_HIDDEN)&&lv_obj_has_flag(cool,LV_OBJ_FLAG_HIDDEN));z3_widget_resize(w,&(z3_rect){0,0,400,280});measure(root);
 resource.quality=Z3_UNAVAILABLE;C(!z3_widget_refresh(w));click(heat,1);C(calls==2&&!strcmp(lv_label_get_text(find(root,"z3_heating_temperature")),"--"));
 init("climate");a("set_temperature",Z3_V_REAL,16,30);f("target_temperature",24.5);f("temperature_step",.5);C(!z3_widget_refresh(w));measure(root);C(!lv_obj_find_by_name(root,"target_low"));click(find(root,"target"),1);C(calls==3&&!strcmp(last,"set_temperature")&&arg.as.real==25);C(model->count==3&&!strcmp(model->meta[2].id,"target"));z3_widget_unmount(w);
 const char *light="{\"domain\":\"light\",\"cols\":20,\"rows\":20,\"elements\":[{\"id\":\"saturation\",\"type\":\"slider\",\"x\":1,\"y\":6,\"w\":18,\"h\":4}]}";
 C(!z3_free_card_parse(light,strlen(light),"light",model,err,sizeof err));init("light");a("set_saturation",Z3_V_INT,0,100);f("saturation",70);w=mount(reg,root,"light",resource.id,&api,light);C(w);z3_widget_resize(w,&(z3_rect){0,0,400,280});measure(root);lv_obj_t *slider=find(root,"saturation");C(lv_slider_get_value(slider)==70);
 C(lv_obj_get_style_bg_opa(slider,LV_PART_INDICATOR)==LV_OPA_COVER);
 C(lv_obj_get_style_bg_opa(slider,LV_PART_KNOB)==LV_OPA_COVER);
 C(lv_obj_get_style_border_width(slider,LV_PART_KNOB)==2);
 C(lv_obj_get_style_pad_left(slider,LV_PART_MAIN)==12);
 lv_slider_set_value(slider,50,LV_ANIM_OFF);lv_obj_send_event(slider,LV_EVENT_RELEASED,NULL);C(calls==4&&!strcmp(last,"set_saturation")&&arg.as.i==50);C(!z3_widget_refresh(w));C(lv_slider_get_value(slider)==70);
 C(lv_obj_get_style_bg_opa(slider,LV_PART_INDICATOR)==LV_OPA_COVER);
 C(lv_obj_get_style_bg_opa(slider,LV_PART_KNOB)==LV_OPA_COVER);
 C(lv_obj_get_style_border_width(slider,LV_PART_KNOB)==2);
 C(lv_obj_get_style_pad_left(slider,LV_PART_MAIN)==12);
 z3_widget_unmount(w);
 const char *color="{\"domain\":\"light\",\"cols\":20,\"rows\":20,\"elements\":[{\"id\":\"color\",\"type\":\"color\",\"x\":1,\"y\":6,\"w\":18,\"h\":4}]}";
 C(!z3_free_card_parse(color,strlen(color),"light",model,err,sizeof err));C(model->elements[0].type==HA_FL_BUTTON);
 init("light");a("set_color_hs",Z3_V_STRING,0,0);a("set_color_xy",Z3_V_STRING,0,0);a("set_color_rgb",Z3_V_STRING,0,0);for(int i=0;i<3;i++)resource.actions[i].has_range=false;
 f("hue",180);f("saturation",70);f("color_x",.3012);f("color_y",.4023);api.invoke_at=invoke_at;
 w=mount(reg,root,"light",resource.id,&api,color);C(w);z3_widget_resize(w,&(z3_rect){0,0,400,280});measure(root);lv_obj_t *top=lv_display_get_layer_top(d);press(find(root,"color"));lv_obj_t *dialog=find(top,"z3_color_dialog");measure(root);
 C(lv_slider_get_value(find(dialog,"H"))==180&&lv_slider_get_value(find(dialog,"S"))==70);change(dialog,"H",90);C(calls==4);press(find(dialog,"z3_color_apply"));C(calls==5&&!strcmp(last,"set_color_hs")&&!strcmp(arg.as.text,"{\"hue\":90,\"saturation\":70}"));C(!lv_obj_find_by_name(top,"z3_color_dialog"));C(resource.fields[0].value.as.real==180);
 press(find(root,"color"));dialog=find(top,"z3_color_dialog");select_mode(dialog,1);C(lv_slider_get_value(find(dialog,"x"))==3012&&lv_slider_get_value(find(dialog,"y"))==4023);change(dialog,"x",9000);C(lv_obj_has_state(find(dialog,"z3_color_apply"),LV_STATE_DISABLED));press(find(dialog,"z3_color_apply"));C(calls==5);change(dialog,"x",2500);press(find(dialog,"z3_color_apply"));C(calls==6&&!strcmp(last,"set_color_xy")&&!strcmp(arg.as.text,"{\"x\":0.2500,\"y\":0.4023}"));
 press(find(root,"color"));dialog=find(top,"z3_color_dialog");select_mode(dialog,2);C(lv_obj_has_state(find(dialog,"z3_color_apply"),LV_STATE_DISABLED));change(dialog,"R",0);change(dialog,"G",0);change(dialog,"B",0);C(lv_obj_has_state(find(dialog,"z3_color_apply"),LV_STATE_DISABLED));change(dialog,"R",255);C(!lv_obj_has_state(find(dialog,"z3_color_apply"),LV_STATE_DISABLED));C(calls==6);press(find(dialog,"z3_color_apply"));C(calls==7&&!strcmp(last,"set_color_rgb")&&!strcmp(arg.as.text,"{\"r\":255,\"g\":0,\"b\":0}"));
 /* Unobserved channels require input; switching modes discards drafts. */
 resource.field_count=1;resource.revision++;C(!z3_widget_refresh(w));press(find(root,"color"));dialog=find(top,"z3_color_dialog");C(lv_obj_has_state(find(dialog,"z3_color_apply"),LV_STATE_DISABLED));change(dialog,"S",20);C(!lv_obj_has_state(find(dialog,"z3_color_apply"),LV_STATE_DISABLED));select_mode(dialog,2);select_mode(dialog,0);C(lv_obj_has_state(find(dialog,"z3_color_apply"),LV_STATE_DISABLED));change(dialog,"S",20);
 /* New revision before refresh: invoke_at conflict. No stale paired write. */
 resource.revision++;press(find(dialog,"z3_color_apply"));C(calls==7&&lv_obj_find_by_name(top,"z3_color_dialog"));C(!z3_widget_refresh(w));C(!lv_obj_find_by_name(top,"z3_color_dialog"));
 press(find(root,"color"));dialog=find(top,"z3_color_dialog");press(find(dialog,"z3_color_cancel"));C(calls==7&&!lv_obj_find_by_name(top,"z3_color_dialog"));
 press(find(root,"color"));z3_widget_set_visible(w,false);C(!lv_obj_find_by_name(top,"z3_color_dialog"));z3_widget_set_visible(w,true);press(find(root,"color"));resource.quality=Z3_UNAVAILABLE;C(!z3_widget_refresh(w));C(!lv_obj_find_by_name(top,"z3_color_dialog"));press(find(root,"color"));C(!lv_obj_find_by_name(top,"z3_color_dialog"));
 resource.quality=Z3_VALID;resource.action_count=1;resource.actions[0].argument=Z3_V_INT;resource.revision++;C(!z3_widget_refresh(w));C(!lv_obj_find_by_name(root,"color"));
 resource.actions[0].argument=Z3_V_STRING;resource.revision++;C(!z3_widget_refresh(w));press(find(root,"color"));C(lv_obj_find_by_name(top,"z3_color_dialog"));z3_widget_unmount(w);C(!lv_obj_find_by_name(top,"z3_color_dialog"));
 /* Exercise the real built-in template through the public host config. */
 init("light");
 resource.fields[0]=(z3_field){.key="area_name",.value={.kind=Z3_V_STRING,.as.text="Hall"}};
 resource.fields[1]=(z3_field){.key="power",.value={.kind=Z3_V_BOOL,.as.b=false}};
 resource.field_count=2;
 const char *styled="{\"domain\":\"light\",\"entity_id\":\"test.device\",\"caption\":\"Desk\","
  "\"options\":{\"bg\":\"#123456\",\"bg_off\":\"#654321\",\"bg_alpha\":60,"
  "\"name_color\":\"#112233\",\"sub_color\":\"#445566\",\"icon_color\":\"#778899\"}}";
 C(!z3_widget_mount_ex(reg,"smarthome.light","lvgl9",resource.id,api,root,styled,strlen(styled),&w));
 z3_widget_resize(w,&(z3_rect){0,0,360,220});measure(root);
 lv_obj_t *title=find(root,"title"),*subtitle=find(root,"z3_card_subtitle"),*bg=find(root,"z3_card_custombg");
 C(!strcmp(lv_label_get_text(title),"Desk"));
 C(!strcmp(lv_label_get_text(subtitle),"Hall · 灯光"));
 C(lv_obj_get_x(title)==lv_obj_get_x(subtitle));
 C(lv_obj_get_y(subtitle)>=lv_obj_get_y(title)+lv_obj_get_height(title));
 C(lv_color_eq(lv_obj_get_style_text_color(title,0),lv_color_hex(0x112233)));
 C(lv_color_eq(lv_obj_get_style_text_color(subtitle,0),lv_color_hex(0x445566)));
 C(lv_color_eq(lv_obj_get_style_bg_color(bg,0),lv_color_hex(0x654321)));
 C(lv_obj_get_style_bg_opa(bg,0)==153);
 const char *presets[]={"dark","light","mint","warm"};
 for(unsigned i=0;i<4;i++){
  C(!z3_theme_preset(presets[i],&palette));
  z3_theme t={pack565(palette.background),pack565(palette.card),pack565(palette.ink),
              pack565(palette.accent),pack565(palette.muted)};
  z3_widget_set_theme(w,&t);measure(root);
  C(lv_color_eq(lv_obj_get_style_border_color(bg,0),lv_color_hex(palette.border)));
  C(lv_color_eq(lv_obj_get_style_bg_color(find(root,"icon"),0),lv_color_hex(0x778899)));
  C(lv_color_eq(lv_obj_get_style_text_color(subtitle,0),lv_color_hex(0x445566)));
  C(lv_obj_get_style_bg_opa(bg,0)==153);
 }
 resource.fields[1].value.as.b=true;strcpy(resource.fields[0].value.as.text,"None");
 resource.revision++;C(!z3_widget_refresh(w));measure(root);
 C(!strcmp(lv_label_get_text(subtitle),"灯光"));
 C(lv_color_eq(lv_obj_get_style_bg_color(bg,0),lv_color_hex(0x123456)));
 z3_widget_unmount(w);
 puts("PASS FreeLayout header, area fallback, colours and power transition");
 init("sensor");
 resource.fields[0]=(z3_field){.key="state_text",.value={.kind=Z3_V_STRING,.as.text="21.00"}};
 resource.fields[1]=(z3_field){.key="unit",.value={.kind=Z3_V_STRING,.as.text="°C"}};
 resource.field_count=2;f("value",21);
 const char *hidden="{\"options\":{\"show_name\":false,\"bg_alpha\":0}}";
 C(!z3_widget_mount_ex(reg,"smarthome.sensor","lvgl9",resource.id,api,root,hidden,strlen(hidden),&w));
 z3_widget_resize(w,&(z3_rect){0,0,240,160});measure(root);
 C(!*lv_label_get_text(find(root,"title"))&&!*lv_label_get_text(find(root,"z3_card_subtitle")));
 C(!strcmp(lv_label_get_text(find(root,"reading")),"21.00°C"));
 C(!*lv_label_get_text(find(root,"status")));
 C(!lv_obj_get_style_bg_opa(lv_obj_get_parent(find(root,"z3_dynamic_runtime_layer")),0));
 z3_widget_unmount(w);
 init("media_player");
 resource.fields[0]=(z3_field){.key="state_text",.value={.kind=Z3_V_STRING,.as.text="playing"}};
 resource.fields[1]=(z3_field){.key="media_title",.value={.kind=Z3_V_STRING,.as.text="Track"}};
 resource.field_count=2;
 C(!z3_widget_mount_ex(reg,"smarthome.media_player","lvgl9",resource.id,api,root,"{}",2,&w));
 z3_widget_resize(w,&(z3_rect){0,0,360,220});measure(root);
 C(!strcmp(lv_label_get_text(find(root,"value")),"Track"));
 C(!strcmp(lv_label_get_text(find(root,"title")),"Test"));
 resource.field_count=1;resource.revision++;C(!z3_widget_refresh(w));
 C(!*lv_label_get_text(find(root,"value"))&&*lv_label_get_text(find(root,"status")));
 z3_widget_unmount(w);
 puts("PASS hidden header, transparent card, sensor reading and media text");
 init("number");
 resource.fields[0]=(z3_field){.key="state_text",.value={.kind=Z3_V_STRING,.as.text="97.0"}};
 resource.fields[1]=(z3_field){.key="unit",.value={.kind=Z3_V_STRING,.as.text=""}};
 resource.field_count=2;f("value",97);
 C(!z3_widget_mount_ex(reg,"smarthome.number","lvgl9",resource.id,api,root,"{}",2,&w));
 z3_widget_resize(w,&(z3_rect){0,0,240,160});measure(root);
 C(!strcmp(lv_label_get_text(find(root,"value")),"97.0"));
 C(!*lv_label_get_text(find(root,"status")));
 z3_widget_unmount(w);
 init("select");
 resource.fields[0]=(z3_field){.key="state_text",.value={.kind=Z3_V_STRING,.as.text="auto"}};
 resource.field_count=1;
 C(!z3_widget_mount_ex(reg,"smarthome.select","lvgl9",resource.id,api,root,"{}",2,&w));
 z3_widget_resize(w,&(z3_rect){0,0,240,160});measure(root);
 C(!strcmp(lv_label_get_text(find(root,"value")),"自动"));
 C(!*lv_label_get_text(find(root,"status")));
 z3_widget_unmount(w);
 init("device_tracker");
 resource.fields[0]=(z3_field){.key="state_text",.value={.kind=Z3_V_STRING,.as.text="home"}};
 resource.field_count=1;
 C(!z3_widget_mount_ex(reg,"smarthome.device_tracker","lvgl9",resource.id,api,root,"{}",2,&w));
 z3_widget_resize(w,&(z3_rect){0,0,240,160});measure(root);
 C(!strcmp(lv_label_get_text(find(root,"value")),"home"));
 C(!*lv_label_get_text(find(root,"status")));
 z3_widget_unmount(w);
 puts("PASS value row is not repeated in the status row (number/select/device_tracker)");
 init("sensor");
 resource.fields[0]=(z3_field){.key="state_text",.value={.kind=Z3_V_STRING,.as.text="21.5"}};
 resource.fields[1]=(z3_field){.key="unit",.value={.kind=Z3_V_STRING,.as.text="°C"}};
 resource.field_count=2;f("value",21.5);
 const char *var_tpl="{\"domain\":\"sensor\",\"cols\":20,\"rows\":20,\"grid\":{\"cols\":20,\"rows\":20},\"elements\":[{\"id\":\"title\",\"type\":\"title\",\"x\":1,\"y\":1,\"w\":18,\"h\":2},{\"id\":\"note\",\"type\":\"text\",\"x\":1,\"y\":8,\"w\":18,\"h\":4,\"text\":\"温度 {{state}} {{unit}} / {{attributes.friendly_name}} / {{attributes.value}} / {{attributes.brightness}} / {{unknown}}\"}]}";
 w=mount(reg,root,"sensor",resource.id,&api,var_tpl);C(w);
 z3_widget_resize(w,&(z3_rect){0,0,360,220});measure(root);
 C(!strcmp(lv_label_get_text(find(root,"note")),"温度 21.5 °C / Test / 21.5 / -- / --"));
 strcpy(resource.fields[0].value.as.text,"22.0");resource.fields[2].value.as.real=22.1;resource.revision++;
 C(!z3_widget_refresh(w));measure(root);
 C(!strcmp(lv_label_get_text(find(root,"note")),"温度 22.0 °C / Test / 22.1 / -- / --"));
 z3_widget_unmount(w);
 puts("PASS text element variable templates ({{state}}/{{unit}}/{{attributes.*}})");
 init("sensor");
 resource.fields[0]=(z3_field){.key="state_text",.value={.kind=Z3_V_STRING,.as.text="21.5"}};
 resource.fields[1]=(z3_field){.key="attributes_json",.value={.kind=Z3_V_STRING,.as.text="{\"battery_level\":95,\"voltage\":3.3,\"ip_address\":\"192.168.50.10\"}"}};
 resource.field_count=2;
 const char *attr_tpl="{\"domain\":\"sensor\",\"cols\":20,\"rows\":20,\"grid\":{\"cols\":20,\"rows\":20},\"elements\":[{\"id\":\"title\",\"type\":\"title\",\"x\":1,\"y\":1,\"w\":18,\"h\":2},{\"id\":\"note\",\"type\":\"text\",\"x\":1,\"y\":8,\"w\":18,\"h\":4,\"text\":\"电量 {{attributes.battery_level}}% / 电压 {{attributes.voltage}}V / IP {{attributes.ip_address}} / 裸 {{ip_address}} / 缺 {{attributes.missing}}\"}]}";
 w=mount(reg,root,"sensor",resource.id,&api,attr_tpl);C(w);
 z3_widget_resize(w,&(z3_rect){0,0,360,220});measure(root);
 C(!strcmp(lv_label_get_text(find(root,"note")),"电量 95% / 电压 3.3V / IP 192.168.50.10 / 裸 192.168.50.10 / 缺 --"));
 z3_widget_unmount(w);
 puts("PASS attributes_json variable fallback");
 const char *invalid="{\"domain\":\"switch\",\"elements\":[{\"id\":\"color\",\"type\":\"color\"}]}";C(z3_free_card_parse(invalid,strlen(invalid),"switch",model,err,sizeof err));
 free(model);z3_widgets_destroy(reg);
#ifdef Z3_TEST_DYNAMIC_MODULE
 C(!dlclose(module));puts("PASS actual dlopen UI factory module, widgets unmounted before dlclose");
#endif
 lv_display_delete(d);lv_deinit();puts("PASS actual LVGL dual setpoints, independent step sizes, missing step, small-card hide, offline rejection, single-target compatibility, saturation binding, HS/XY/RGB colour dialog, draft validation, revision conflict, lifecycle and parser compatibility");return 0;
}

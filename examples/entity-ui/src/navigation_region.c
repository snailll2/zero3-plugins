#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "navigation_region.h"
#include "z3_theme_palette.h"
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
static void nav_click(lv_event_t *e){z3_navigation *w=lv_event_get_user_data(e);const char *id=lv_obj_get_name(lv_event_get_target(e));if(id&&w->show)(void)w->show(w->context,id);}
static unsigned locale_index(z3_navigation *w){for(unsigned i=0;i<z3_i18n_locale_count(w->i18n);i++)if(!strcmp(z3_i18n_locale(w->i18n),z3_i18n_locale_at(w->i18n,i)))return i;return 0;}
static void locale_changed(lv_event_t *e){z3_navigation *w=lv_event_get_user_data(e);lv_obj_t *dd=lv_event_get_target(e);unsigned i=lv_dropdown_get_selected(dd);const char *loc=z3_i18n_locale_at(w->i18n,i);if(!loc||!w->set_locale||w->set_locale(w->context,loc))lv_dropdown_set_selected(dd,locale_index(w));}
static void settings_click(lv_event_t *e){z3_navigation *w=lv_event_get_user_data(e);if(w->open_settings)w->open_settings(w->context);}
static void plugins_click(lv_event_t *e){z3_navigation *w=lv_event_get_user_data(e);if(w->open_plugins)w->open_plugins(w->context);}
/* "#rrggbb" as the layout stores it; anything else means "follow the theme". */
static bool custom_color(const char *text,uint32_t *out){
 if(!text||text[0]!='#'||strlen(text)!=7)return false;uint32_t v=0;
 for(const char *c=text+1;*c;c++){unsigned d=*c>='0'&&*c<='9'?(unsigned)(*c-'0'):*c>='a'&&*c<='f'?(unsigned)(*c-'a'+10):*c>='A'&&*c<='F'?(unsigned)(*c-'A'+10):16;if(d>15)return false;v=v<<4|d;}
 *out=v;return true;
}
/* The original home navigation's icon keys, resolved against the image descriptors the host
 * exports (the card adapter does the same). An unknown key falls back to the house, so a
 * screen never shows an empty tile. */
static const void *asset(const char *key,bool active){
 static const struct{const char *key,*on,*off;} icons[]={
  {"light","z3_bulb_on_24","z3_bulb_muted_24"},{"ceiling_light","z3_bulb_on_24","z3_bulb_muted_24"},{"lamp","z3_bulb_on_24","z3_bulb_muted_24"},{"lightbulb","z3_bulb_on_24","z3_bulb_muted_24"},
  {"climate","z3_climate_on_24","z3_climate_off_24"},{"snowflake","z3_climate_on_24","z3_climate_off_24"},
  {"fan","z3_fan_on_24","z3_fan_off_24"},{"aircon","z3_fan_on_24","z3_fan_off_24"},{"fresh_air","z3_fan_on_24","z3_fan_off_24"},
  {"cover","z3_curtain_on_24","z3_curtain_off_24"},{"curtain","z3_curtain_on_24","z3_curtain_off_24"},{"blinds","z3_curtain_on_24","z3_curtain_off_24"},
  {"switch","z3_switch_on_24","z3_switch_off_24"},{"outlet","z3_switch_on_24","z3_switch_off_24"},{"plug","z3_switch_on_24","z3_switch_off_24"},{"toggle-left","z3_switch_on_24","z3_switch_off_24"},
  {"lock","z3_lock_accent_24","z3_lock_muted_24"},{"security","z3_lock_accent_24","z3_lock_muted_24"},
  {"scene","z3_scene_accent_24","z3_scene_muted_24"},{"scenes","z3_scene_accent_24","z3_scene_muted_24"},{"automation","z3_scene_accent_24","z3_scene_muted_24"},{"script","z3_scene_accent_24","z3_scene_muted_24"},
  {"clock","z3_clock_accent_21","z3_clock_accent_21"},{"weather","z3_cloud_accent_26","z3_cloud_accent_26"},
  {"camera","z3_camera_on_24","z3_camera_muted_24"},{"video","z3_camera_on_24","z3_camera_muted_24"},
  {"network","z3_ethernet_accent_21","z3_ethernet_muted_21"},{"phone","z3_phone_accent_26","z3_phone_accent_26"},{"intercom","z3_phone_accent_26","z3_phone_accent_26"},
  {"sensor","z3_temp_accent_26","z3_temp_accent_21"},{"thermometer","z3_temp_accent_26","z3_temp_accent_21"},
  {"settings","z3_settings_accent_21","z3_settings_muted_21"},{"grid","z3_grid_accent_21","z3_grid_muted_21"}};
 const char *name=NULL;
 for(size_t i=0;key&&i<sizeof icons/sizeof icons[0];i++)if(!strcmp(icons[i].key,key)){name=active?icons[i].on:icons[i].off;break;}
 /* home, house and the room keys all share the house icon */
 if(!name)name=active?"z3_home_accent_24":"z3_home_muted_24";
 const void *const *symbol=dlsym(RTLD_DEFAULT,name);return symbol?*symbol:NULL;
}
/* One tile of the original nav_vertical template: radius 12, no border, icon above the
 * name with the pair centred as a group; only a selected screen carries a background. */
static lv_obj_t *tile(z3_navigation *w,lv_obj_t *parent,int width,int height,const char *name,const char *title,const char *icon,bool selected,uint32_t text,uint32_t glyph,lv_event_cb_t click){
 const z3_theme_palette_t *theme=z3_theme_current();lv_obj_t *b=lv_obj_create(parent);lv_obj_remove_style_all(b);
 lv_obj_set_name(b,name);lv_obj_set_size(b,width,height);lv_obj_set_style_radius(b,12,0);
 lv_obj_set_style_bg_color(b,lv_color_hex(theme->active_tint),0);lv_obj_set_style_bg_opa(b,selected?LV_OPA_COVER:LV_OPA_TRANSP,0);
 lv_obj_add_flag(b,LV_OBJ_FLAG_CLICKABLE);lv_obj_clear_flag(b,LV_OBJ_FLAG_SCROLLABLE);lv_obj_set_ext_click_area(b,10);
 /* The label is created first: the settings and plugins tiles are read through child 0. */
 lv_obj_t *l=lv_label_create(b);lv_obj_set_name(l,"z3_nav_title");lv_obj_set_style_text_font(l,w->font14,0);lv_obj_set_style_text_color(l,lv_color_hex(text),0);
 lv_obj_set_width(l,LV_PCT(94));lv_obj_set_height(l,26);lv_label_set_long_mode(l,LV_LABEL_LONG_DOT);lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_CENTER,0);lv_label_set_text(l,title);
 const void *src=asset(icon,selected);lv_obj_t *image=NULL;
 if(src){image=lv_image_create(b);lv_image_set_src(image,src);lv_image_set_inner_align(image,LV_IMAGE_ALIGN_CONTAIN);lv_obj_set_size(image,26,26);
  lv_obj_set_style_image_recolor(image,lv_color_hex(glyph),0);lv_obj_set_style_image_recolor_opa(image,LV_OPA_COVER,0);lv_obj_clear_flag(image,LV_OBJ_FLAG_CLICKABLE);}
 int off=(height-54)/2;if(off<0)off=0;
 if(image){lv_obj_align(image,LV_ALIGN_TOP_MID,0,off);lv_obj_align(l,LV_ALIGN_BOTTOM_MID,0,-off);}else lv_obj_align(l,LV_ALIGN_CENTER,0,0);
 if(click)lv_obj_add_event_cb(b,click,LV_EVENT_CLICKED,w);
 return b;
}
void z3_navigation_render(z3_navigation *w,const z3_layout_config_t *cfg,int active){
 if(!w||!w->rail||!cfg||cfg->screen_count<1||cfg->screen_count>Z3_MAX_SCREENS)return;
 const z3_theme_palette_t *theme=z3_theme_current();
 /* Colours of the active screen apply to the whole rail, as in the original home. */
 const z3_screen_config_t *screen=&cfg->screens[active>=0&&active<cfg->screen_count?active:0];uint32_t nav_text=0,nav_icon=0;
 bool has_text=custom_color(screen->nav_text,&nav_text),has_icon=custom_color(screen->nav_icon,&nav_icon);
 lv_obj_clean(w->rail);lv_obj_set_flex_flow(w->rail,LV_FLEX_FLOW_COLUMN);lv_obj_set_flex_align(w->rail,LV_FLEX_ALIGN_START,LV_FLEX_ALIGN_CENTER,LV_FLEX_ALIGN_CENTER);lv_obj_set_style_pad_row(w->rail,6,0);
 lv_obj_update_layout(w->rail);int width=lv_obj_get_content_width(w->rail),height=lv_obj_get_content_height(w->rail);
 /* Tile height as the original shares the rail: one share per screen and per entry, 56..92 px.
  * The entries are pinned to the bottom corner; the screens scroll above them. */
 int entries=(w->open_settings?1:0)+(w->open_plugins?1:0);bool language=w->i18n&&!w->locale_in_settings;
 int share=height>0?(height-8-cfg->screen_count*4)/(cfg->screen_count+entries):64;int item_h=share<56?56:share>92?92:share;
 int room=height-entries*(item_h+6)-(language?46:0)-2;if(height<1||room<item_h)room=0;
 int tile_w=width>4?width-4:width;
 lv_obj_t *scroller=lv_obj_create(w->rail);lv_obj_remove_style_all(scroller);lv_obj_set_name(scroller,"zero3_navigation_screens");
 lv_obj_set_size(scroller,LV_PCT(100),room?room:LV_SIZE_CONTENT);lv_obj_set_style_pad_all(scroller,0,0);lv_obj_set_style_pad_row(scroller,4,0);
 lv_obj_set_flex_flow(scroller,LV_FLEX_FLOW_COLUMN);lv_obj_set_flex_align(scroller,LV_FLEX_ALIGN_START,LV_FLEX_ALIGN_CENTER,LV_FLEX_ALIGN_CENTER);
 lv_obj_add_flag(scroller,LV_OBJ_FLAG_SCROLLABLE);lv_obj_set_scroll_dir(scroller,LV_DIR_VER);lv_obj_set_scrollbar_mode(scroller,LV_SCROLLBAR_MODE_OFF);
 for(int i=0;i<cfg->screen_count;i++){const z3_screen_config_t *s=&cfg->screens[i];bool on=i==active;
  tile(w,scroller,tile_w,item_h,s->id,s->name[0]?s->name:s->id,s->icon[0]?s->icon:"home",on,has_text?nav_text:on?theme->accent:theme->muted,has_icon?nav_icon:on?theme->accent:theme->muted,nav_click);}
 if(room&&cfg->screen_count*(item_h+4)<=room)lv_obj_clear_flag(scroller,LV_OBJ_FLAG_SCROLLABLE);
 if(w->open_plugins)tile(w,w->rail,tile_w,item_h,"zero3_plugins",z3_tr(w->i18n,"zero3.home.plugins","插件"),"grid",false,theme->muted,theme->muted,plugins_click);
 /* zero3.home.plugins stays platform-shared: the native plugin page
  * queries the same key, so only the settings tile moves to the plugin namespace. */
 if(w->open_settings)tile(w,w->rail,tile_w,item_h,"zero3_settings",z3_tr(w->i18n,"plugin.entity-ui.home.settings","设置"),"settings",false,theme->muted,theme->muted,settings_click);
 if(language){lv_obj_t *dd=lv_dropdown_create(w->rail);lv_obj_set_name(dd,"zero3_language");lv_obj_set_width(dd,LV_PCT(100));lv_obj_set_height(dd,40);lv_obj_set_style_text_font(dd,w->font12,0);lv_obj_set_style_text_font(lv_dropdown_get_list(dd),w->font12,0);lv_dropdown_set_symbol(dd,NULL);char options[8448]={0};size_t used=0;for(size_t i=0;i<z3_i18n_locale_count(w->i18n);i++){const char *l=z3_i18n_locale_at(w->i18n,i);const char *name=!strcmp(l,"zh-CN")?"简体":!strcmp(l,"en-US")?"English":!strcmp(l,"zh-TW")?"繁體":l;int n=snprintf(options+used,sizeof options-used,"%s%s",i?"\n":"",name);if(n<0||(size_t)n>=sizeof options-used)break;used+=(size_t)n;}lv_dropdown_set_options(dd,options);lv_dropdown_set_selected(dd,locale_index(w));lv_obj_add_event_cb(dd,locale_changed,LV_EVENT_VALUE_CHANGED,w);}
}

static lv_obj_t *entry_title(lv_obj_t *rail,const char *entry){lv_obj_t *b=lv_obj_find_by_name(rail,entry);return b&&lv_obj_get_child_count(b)?lv_obj_get_child(b,0):NULL;}
void z3_navigation_localize(z3_navigation *w){if(!w||!w->rail)return;lv_obj_t *l=entry_title(w->rail,"zero3_settings");if(l)lv_label_set_text(l,z3_tr(w->i18n,"plugin.entity-ui.home.settings","设置"));l=entry_title(w->rail,"zero3_plugins");if(l)lv_label_set_text(l,z3_tr(w->i18n,"zero3.home.plugins","插件"));lv_obj_t *dd=lv_obj_find_by_name(w->rail,"zero3_language");if(dd)lv_dropdown_set_selected(dd,locale_index(w));}
void z3_navigation_destroy(z3_navigation *w){if(!w)return;if(w->rail)lv_obj_clean(w->rail);memset(w,0,sizeof *w);}

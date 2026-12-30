/* LVGL 9 native Widget Factory; only owns children of host parent. */
#include <z3/ui_factory_plugin.h>
#include <lvgl.h>
#include <yyjson.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <math.h>
/* Host i18n channel for widget-factory modules (guide 03A §4.1): the exports
 * are weak, so old hosts or an unready instance fall back to the literal.
 * Chain: language pack > plugin catalog (active locale) > default catalog >
 * fallback. The result is borrowed until the next tr() call on this thread —
 * consume it in the same text/format call or copy it (tr_copy). */
extern void *z3_ui_host_i18n(void) __attribute__((weak));
extern const char *z3_tr(const void *i,const char *key,const char *fallback) __attribute__((weak));
static const char *tr(const char *key,const char *fallback){
 if(z3_ui_host_i18n&&z3_tr){const void *i=z3_ui_host_i18n();if(i)return z3_tr(i,key,fallback);}
 return fallback;
}
/* Copy one translation: the borrowed hook result dies at the next tr() call. */
static void tr_copy(char *dst,size_t cap,const char *key,const char *fb){const char *s=tr(key,fb);snprintf(dst,cap,"%s",s);}
static const char *keys[]={"5h","day","week","month"};
/* Display names of the four periods and the history range selector. */
static const char *const period_keys[]={"plugin.ai-plan-ui.period.5h","plugin.ai-plan-ui.period.day","plugin.ai-plan-ui.period.week","plugin.ai-plan-ui.period.month"};
static const char *const period_fb[]={"近5小时","每日","每周","每月"};
static const char *const range_keys[]={"plugin.ai-plan-ui.range.recent","plugin.ai-plan-ui.range.24h","plugin.ai-plan-ui.range.7d","plugin.ai-plan-ui.range.30d"};
static const char *const range_fb[]={"近期","24小时","7天","30天"};
static const char *period_name(int i){return tr(period_keys[i],period_fb[i]);}
static const uint32_t default_colors[]={0x60a5fa,0xfbbf24,0x2dd4bf,0xc084fc};
typedef struct {lv_timer_t *timer;lv_obj_t *root,*title,*status,*label[4],*plot[4],*val[4],*countdown[4],*center;int light,style,enabled[4],remaining,show_reset,w,h;uint32_t colors[4];double value[4];int64_t reset[4];char name[96],title_override[65],vendor[25];char api_text[4][32];int api_valid;int severity[4],forecast[4],health;z3_quality quality;lv_color_t fg,bg,track;} view;
static const z3_value *get(const z3_resource *r,const char *key){if(!r)return NULL;for(size_t i=0;i<r->field_count&&i<Z3_FIELD_MAX;i++)if(!strcmp(key,r->fields[i].key))return &r->fields[i].value;return NULL;}
static lv_color_t rgb565(uint16_t n){return lv_color_make((uint8_t)(((n>>11)&31)*255/31),(uint8_t)(((n>>5)&63)*255/63),(uint8_t)((n&31)*255/31));}
/* The exact 9.6 target SDK deprecates generic flag mutations. Keep the
 * older LVGL 9 source/header-only developer path behavior unchanged. */
static void hide(lv_obj_t *o,int h){
 if(!o)return;
#if LVGL_VERSION_MAJOR == 9 && LVGL_VERSION_MINOR < 6
 if(h)lv_obj_add_flag(o,LV_OBJ_FLAG_HIDDEN);else lv_obj_remove_flag(o,LV_OBJ_FLAG_HIDDEN);
#else
 lv_obj_set_hidden(o,h!=0);
#endif
}
static void disable_scroll(lv_obj_t *o){
#if LVGL_VERSION_MAJOR == 9 && LVGL_VERSION_MINOR < 6
 lv_obj_remove_flag(o,LV_OBJ_FLAG_SCROLLABLE);
#else
 lv_obj_set_scrollable(o,false);
#endif
}
static void disable_click(lv_obj_t *o){
#if LVGL_VERSION_MAJOR == 9 && LVGL_VERSION_MINOR < 6
 lv_obj_remove_flag(o,LV_OBJ_FLAG_CLICKABLE);
#else
 lv_obj_set_clickable(o,false);
#endif
}
static void pos(lv_obj_t *o,int x,int y,int w,int h){if(!o)return;lv_obj_set_pos(o,x,y);lv_obj_set_size(o,w>1?w:1,h>1?h:1);}
/* The FreeLayout host exports the editor's CJK fonts (z3_px*) as dynamic
 * symbols; the default Montserrat fonts carry Latin glyphs only, so Chinese
 * titles and data-source names rendered as empty boxes. Weak references keep
 * the module loadable in host-side render tests without the editor fonts. */
extern lv_font_t *z3_px11 __attribute__((weak));
extern lv_font_t *z3_px12 __attribute__((weak));
extern lv_font_t *z3_px14 __attribute__((weak));
extern lv_font_t *z3_px16 __attribute__((weak));
extern lv_font_t *z3_px18 __attribute__((weak));
extern lv_font_t *z3_px20 __attribute__((weak));
extern lv_font_t *z3_px24 __attribute__((weak));
extern lv_font_t *z3_px31 __attribute__((weak));
static lv_font_t *host_slot(lv_font_t **slot){return slot?*slot:NULL;}
static const lv_font_t *cjk_font(int size){
 lv_font_t *f=NULL;
 if(size>=32)f=host_slot(&z3_px31);
 else if(size>=24)f=host_slot(&z3_px24);
 else if(size>=20)f=host_slot(&z3_px20);
 else if(size>=18)f=host_slot(&z3_px18);
 else if(size>=16)f=host_slot(&z3_px16);
 else if(size>=14)f=host_slot(&z3_px14);
 else if(size>=12)f=host_slot(&z3_px12);
 else f=host_slot(&z3_px11);
 return f;
}
/* Fonts are selected only if present in the target LVGL configuration. */
static const lv_font_t *font(int size){
 const lv_font_t *cjk=cjk_font(size);
 if(cjk)return cjk;
#if LV_FONT_MONTSERRAT_32
 if(size>=32)return &lv_font_montserrat_32;
#endif
#if LV_FONT_MONTSERRAT_24
 if(size>=24)return &lv_font_montserrat_24;
#endif
#if LV_FONT_MONTSERRAT_20
 if(size>=20)return &lv_font_montserrat_20;
#endif
#if LV_FONT_MONTSERRAT_16
 if(size>=16)return &lv_font_montserrat_16;
#endif
#if LV_FONT_MONTSERRAT_12
 if(size<=12)return &lv_font_montserrat_12;
#endif
 return LV_FONT_DEFAULT;
}
static void txt(lv_obj_t *o,const char *s,int x,int y,int w,int h,int size,int align,lv_color_t color){
 /* LVGL 9.6 style setters lack a same-value short path: every set runs two
  * unconditional invalidates and TEXT_FONT also triggers a parent re-layout.
  * The 1s refresh timer replays the card each tick, so compare before set.
  * pos()/size/hide()/lv_label_set_text already short-circuit in this tree. */
 const lv_font_t *f=font(size);
 if(lv_obj_get_style_text_font(o,0)!=f)lv_obj_set_style_text_font(o,f,0);
 if(lv_obj_get_style_text_align(o,0)!=(lv_text_align_t)align)lv_obj_set_style_text_align(o,align,0);
 if(!lv_color_eq(lv_obj_get_style_text_color(o,0),color))lv_obj_set_style_text_color(o,color,0);
 lv_label_set_text(o,s);pos(o,x,y,w,h);hide(o,0);
}
static int min(int a,int b){return a<b?a:b;}
static lv_color_t accent(view *v,int i){uint32_t c=v->colors[i];if(v->light){unsigned r=(c>>16)&255,g=(c>>8)&255,b=c&255;c=((r*65/100)<<16)|((g*65/100)<<8)|(b*65/100);}return lv_color_hex(c);}
static void format_count(int64_t x,char *out,size_t cap){if(x>=1000000000LL)snprintf(out,cap,"%.1fB",(double)x/1000000000.0);else if(x>=1000000LL)snprintf(out,cap,"%.1fM",(double)x/1000000.0);else if(x>=1000LL)snprintf(out,cap,"%.1fK",(double)x/1000.0);else snprintf(out,cap,"%lld",(long long)x);}
static lv_color_t alarm_color(view *v,int severity){return severity==2?lv_color_hex(v->light?0xb91c1c:0xf87171):severity==1?lv_color_hex(v->light?0x925200:0xfbbf24):severity==0?lv_color_hex(v->light?0x08765b:0x2dd4bf):v->fg;}
static void render(view *v){
 int n=0;for(int i=0;i<4;i++)n+=v->enabled[i];
 int w=v->w,h=v->h, pad=w<150?2:6, small=w<160||h<116;
 int top=small?18:30,bottom=small?0:18,room=h-top-bottom;
 if(room<1)room=1;
 txt(v->title,*v->title_override?v->title_override:v->name,pad,1,w-pad*2,top,small?12:20,LV_TEXT_ALIGN_LEFT,v->fg);
 hide(v->status,small);if(!small)txt(v->status,v->quality==Z3_VALID?(v->remaining?tr("plugin.ai-plan-ui.status.remaining","剩余额度"):tr("plugin.ai-plan-ui.status.used","已用额度")):v->quality==Z3_STALE?tr("plugin.ai-plan-ui.status.stale_sample","过期 | 最后采样"):tr("plugin.ai-plan-ui.status.unavailable","不可用"),pad,h-bottom,w-pad*2,bottom,12,LV_TEXT_ALIGN_LEFT,v->fg);
 hide(v->center,1);for(int i=0;i<4;i++){hide(v->label[i],1);hide(v->val[i],1);hide(v->countdown[i],1);hide(v->plot[i],1);}
 if(v->style==6){
  int footer=h>=110?18:0;int cell=(h-top-footer)/4;for(int i=0;i<4;i++){int severity=v->quality==Z3_VALID?v->severity[i]:-1;char state[16],text[48];snprintf(state,sizeof state,"%s",severity==2?tr("plugin.ai-plan-ui.severity.critical","严重"):severity==1?tr("plugin.ai-plan-ui.severity.warning","警告"):severity==0?tr("plugin.ai-plan-ui.severity.normal","正常"):tr("plugin.ai-plan-ui.severity.na","无"));if(v->quality==Z3_VALID&&v->forecast[i]==1){const char *eta=tr("plugin.ai-plan-ui.status.eta"," | 预计耗尽!");snprintf(text,sizeof text,"%s%s",state,eta);}else snprintf(text,sizeof text,"%s",state);int y=top+i*cell;txt(v->label[i],w<240&&i==3?tr("plugin.ai-plan-ui.period.abbr.mo","月"):period_name(i),pad,y,w/4-pad,cell,small?12:16,LV_TEXT_ALIGN_LEFT,v->fg);txt(v->val[i],text,w/4,y,w-w/4-pad,cell,small||cell<24?12:16,LV_TEXT_ALIGN_RIGHT,alarm_color(v,severity==0&&v->forecast[i]==1?1:severity));}
  if(footer){const char *status=v->quality!=Z3_VALID?tr("plugin.ai-plan-ui.status.unavailable","不可用"):v->health==0?tr("plugin.ai-plan-ui.health.ok","采集器正常"):v->health==1?tr("plugin.ai-plan-ui.health.failed","采集失败"):v->health==2?(w<200?tr("plugin.ai-plan-ui.health.auth","认证被拒"):tr("plugin.ai-plan-ui.health.auth_full","认证 / 权限被拒")):v->health==3?tr("plugin.ai-plan-ui.health.timeout","采集超时"):(w<200?tr("plugin.ai-plan-ui.health.unknown_off","未知 / 关闭"):tr("plugin.ai-plan-ui.health.unknown","健康未知 / 告警关闭"));txt(v->status,status,pad,h-footer,w-pad*2,footer,12,LV_TEXT_ALIGN_LEFT,alarm_color(v,v->quality==Z3_VALID?(v->health==2?2:v->health==1||v->health==3?1:v->health==0?0:-1):-1));}return;
 }
 if(v->style==5){
  static const char *const api_keys[]={"plugin.ai-plan-ui.api.tokens_1d","plugin.ai-plan-ui.api.tokens_7d","plugin.ai-plan-ui.api.tokens_30d","plugin.ai-plan-ui.api.cost_30d"};
  static const char *const api_fb[]={"昨日 Token","近7日 Token","近30日 Token","近30日费用"};
  int cols=(w>=260&&!small)?2:1, rows=(4+cols-1)/cols, cellw=(w-pad*2)/cols, cellh=room/rows;
  for(int i=0;i<4;i++){int col=i%cols,row=i/cols,x=pad+col*cellw,y=top+row*cellh;int fs=small?14:(cellw>=150?24:18);txt(v->label[i],tr(api_keys[i],api_fb[i]),x,y,cellw-4,18,12,LV_TEXT_ALIGN_LEFT,v->fg);const char *value=v->api_valid?v->api_text[i]:tr("plugin.ai-plan-ui.value.na","无数据");txt(v->val[i],value,x,y+18,cellw-4,cellh>38?cellh-20:20,fs,LV_TEXT_ALIGN_LEFT,i==3?lv_color_hex(0x2dd4bf):v->fg);}
  if(!small)txt(v->status,v->quality==Z3_STALE?tr("plugin.ai-plan-ui.api.stale","过期 | 分析数据可能延迟至多24小时"):!v->api_valid?tr("plugin.ai-plan-ui.api.waiting","等待 Claude Console 分析数据"):tr("plugin.ai-plan-ui.api.org_analytics","组织 API 分析 · 非订阅额度"),pad,h-bottom,w-pad*2,bottom,10,LV_TEXT_ALIGN_LEFT,v->fg);
  return;
 }
 if(!n){if(!small)txt(v->status,tr("plugin.ai-plan-ui.status.no_periods","未选择周期"),pad,h-bottom,w-pad*2,bottom,12,LV_TEXT_ALIGN_LEFT,v->fg);return;}
 int row=room/n, col=(w-pad*2)/n, ring=min(w*53/100,room)-8;
 int rings=v->style==1&&!small&&w>=220&&ring>=n*18+22;
 int columns=v->style==4&&!small&&col>=45&&room>=94;
 int gauges=v->style==2&&!small&&col>=62&&room>=100;
 int numbers=v->style==3&&!small&&col>=55&&room>=70;
 int j=0;int64_t now=time(NULL);
 for(int i=0;i<4;i++){
  if(!v->enabled[i])continue;
  double p=v->value[i];if(v->reset[i]>0&&v->reset[i]<=now)p=-1;if(p>=0&&v->remaining)p=100-p;
  int valid=p>=0,shown=valid?(int)lround(p):0;char value[16],reset[32]="";lv_color_t color=valid?accent(v,i):v->fg;
  if(valid)snprintf(value,sizeof value,"%.0f%%",p);else strcpy(value,tr("plugin.ai-plan-ui.value.na","无数据"));
  int64_t left=v->reset[i]-now;
  if(v->show_reset&&valid&&v->reset[i]>0&&left>0&&!small){if(left>=86400)snprintf(reset,sizeof reset,"%lldd %lldh",(long long)(left/86400),(long long)(left%86400/3600));else if(left>=3600)snprintf(reset,sizeof reset,"%lldh %lldm",(long long)(left/3600),(long long)(left%3600/60));else snprintf(reset,sizeof reset,"%lldm",(long long)((left+59)/60));}
  if(rings){
   int d=ring-j*18, cx=w*53/200,cy=top+room/2,x=w*55/100,y=top+j*row;
   if(valid){pos(v->plot[i],cx-d/2,cy-d/2,d,d);hide(v->plot[i],0);lv_arc_set_value(v->plot[i],shown);if(lv_obj_get_style_arc_width(v->plot[i],LV_PART_MAIN)!=7)lv_obj_set_style_arc_width(v->plot[i],7,LV_PART_MAIN);if(lv_obj_get_style_arc_width(v->plot[i],LV_PART_INDICATOR)!=7)lv_obj_set_style_arc_width(v->plot[i],7,LV_PART_INDICATOR);}
   if(j==0){int inner=ring-(n-1)*18-16;int fs=inner>=85?32:inner>=58?24:12;txt(v->center,value,cx-inner/2,cy-18,inner,36,fs,LV_TEXT_ALIGN_CENTER,color);}
   txt(v->label[i],period_name(i),x,y,w-x-pad,16,12,LV_TEXT_ALIGN_LEFT,v->fg);
   txt(v->val[i],value,x,y+16,w-x-pad,26,24,LV_TEXT_ALIGN_LEFT,color);
   if(*reset&&row>=58)txt(v->countdown[i],reset,x,y+43,w-x-pad,15,12,LV_TEXT_ALIGN_LEFT,v->fg);
  }else if(columns||gauges||numbers){
   int x=pad+j*col, d=min(col-8,room-48), cy=top+room/2-8;
   txt(v->label[i],period_name(i),x,top,col,18,12,LV_TEXT_ALIGN_CENTER,v->fg);
   if(columns){int bh=room-63,bw=min(28,col/3);txt(v->val[i],value,x,top+18,col,30,24,LV_TEXT_ALIGN_CENTER,color);if(valid){pos(v->plot[i],x+(col-bw)/2,top+46,bw,bh);hide(v->plot[i],0);lv_bar_set_value(v->plot[i],shown,LV_ANIM_OFF);}}
   else if(gauges){if(valid){pos(v->plot[i],x+(col-d)/2,cy-d/2,d,d);hide(v->plot[i],0);lv_arc_set_value(v->plot[i],shown);}txt(v->val[i],value,x,cy-12,col,28,d>=80?20:12,LV_TEXT_ALIGN_CENTER,color);}
   else txt(v->val[i],value,x,cy-18,col,42,col>=85?32:24,LV_TEXT_ALIGN_CENTER,color);
   if(*reset)txt(v->countdown[i],reset,x,top+room-16,col,16,12,LV_TEXT_ALIGN_CENTER,v->fg);
  }else{
   int y=top+j*row, bar=v->style==0&&!small&&row>=33, fs=small||row<28?12:20;
   int valw=min(w/3,80);txt(v->label[i],period_name(i),pad,y,w-pad*2-valw,row,small?12:16,LV_TEXT_ALIGN_LEFT,v->fg);
   txt(v->val[i],value,w-pad-valw,y,valw,min(row,28),fs,LV_TEXT_ALIGN_RIGHT,color);
   if(bar&&valid){pos(v->plot[i],pad,y+24,w-pad*2,8);hide(v->plot[i],0);lv_bar_set_value(v->plot[i],shown,LV_ANIM_OFF);}
   if(*reset&&row>=(bar?50:36))txt(v->countdown[i],reset,pad,y+(bar?34:20),w-pad*2,16,12,LV_TEXT_ALIGN_LEFT,v->fg);
  }
  j++;
 }
}
static void refresh_timer(lv_timer_t *t){render(lv_timer_get_user_data(t));}
static int create(z3_widget *widget,void *parent,void **out,int style){if(!parent||!out)return Z3_INVALID;view *v=calloc(1,sizeof *v);if(!v)return Z3_FAILED;v->style=style;v->health=-1;for(int i=0;i<4;i++)v->severity[i]=v->forecast[i]=-1;v->fg=lv_color_hex(0xe2e8f0);v->enabled[0]=v->enabled[2]=v->enabled[3]=1;v->show_reset=1;v->w=220;v->h=150;strcpy(v->name,"AI Plan");for(int i=0;i<4;i++){v->value[i]=-1;v->colors[i]=default_colors[i];}const char *json=NULL;size_t len=0;if(!z3_widget_instance_config(widget,&json,&len)&&json&&len){yyjson_doc *d=yyjson_read(json,len,0);if(d){yyjson_val *o=yyjson_doc_get_root(d);const char *title=yyjson_get_str(yyjson_obj_get(o,"title"));if(title)snprintf(v->title_override,sizeof v->title_override,"%s",title);for(int i=0;i<4;i++){char k[32];snprintf(k,sizeof k,"show_%s",keys[i]);yyjson_val *x=yyjson_obj_get(o,k);if(yyjson_is_bool(x))v->enabled[i]=yyjson_get_bool(x);snprintf(k,sizeof k,"color_%s",keys[i]);x=yyjson_obj_get(o,k);const char *hex=yyjson_get_str(x);if(hex&&strlen(hex)==6&&strspn(hex,"0123456789abcdefABCDEF")==6)v->colors[i]=(uint32_t)strtoul(hex,NULL,16);}yyjson_val *x=yyjson_obj_get(o,"remaining");if(yyjson_is_bool(x))v->remaining=yyjson_get_bool(x);x=yyjson_obj_get(o,"show_reset");if(yyjson_is_bool(x))v->show_reset=yyjson_get_bool(x);yyjson_doc_free(d);}}
 v->root=lv_obj_create(parent);disable_scroll(v->root);lv_obj_set_style_pad_all(v->root,0,0);lv_obj_set_style_border_width(v->root,0,0);lv_obj_set_style_bg_opa(v->root,LV_OPA_TRANSP,0);v->title=lv_label_create(v->root);v->status=lv_label_create(v->root);v->center=lv_label_create(v->root);lv_label_set_long_mode(v->center,LV_LABEL_LONG_DOT);lv_label_set_long_mode(v->title,LV_LABEL_LONG_DOT);for(int i=0;i<4;i++){if(style==0||style==4){v->plot[i]=lv_bar_create(v->root);lv_bar_set_range(v->plot[i],0,100);lv_obj_set_style_pad_all(v->plot[i],0,LV_PART_MAIN);lv_obj_set_style_radius(v->plot[i],5,LV_PART_MAIN);lv_obj_set_style_radius(v->plot[i],5,LV_PART_INDICATOR);lv_obj_set_style_bg_color(v->plot[i],lv_color_hex(v->colors[i]),LV_PART_INDICATOR);}else if(style!=3&&style!=5&&style!=6){v->plot[i]=lv_arc_create(v->root);lv_arc_set_range(v->plot[i],0,100);lv_arc_set_bg_angles(v->plot[i],0,style==1?360:270);lv_arc_set_rotation(v->plot[i],style==1?270:135);lv_obj_remove_style(v->plot[i],NULL,LV_PART_KNOB);disable_click(v->plot[i]);lv_obj_set_style_arc_width(v->plot[i],5,LV_PART_MAIN);lv_obj_set_style_arc_width(v->plot[i],5,LV_PART_INDICATOR);lv_obj_set_style_arc_color(v->plot[i],lv_color_hex(v->colors[i]),LV_PART_INDICATOR);}v->label[i]=lv_label_create(v->root);v->val[i]=lv_label_create(v->root);v->countdown[i]=lv_label_create(v->root);lv_label_set_long_mode(v->val[i],LV_LABEL_LONG_DOT);lv_label_set_long_mode(v->countdown[i],LV_LABEL_LONG_DOT);lv_label_set_long_mode(v->label[i],LV_LABEL_LONG_DOT);lv_obj_set_style_text_color(v->label[i],lv_color_hex(v->colors[i]),0);}lv_obj_move_foreground(v->center);lv_obj_set_size(v->root,LV_PCT(100),LV_PCT(100));v->timer=lv_timer_create(refresh_timer,1000,v);*out=v;render(v);return Z3_OK;}
#define CREATOR(fn,style) static int fn(z3_widget *w,void *p,void **o){return create(w,p,o,style);}
CREATOR(bars,0) CREATOR(rings,1) CREATOR(gauges,2) CREATOR(numbers,3) CREATOR(columns,4) CREATOR(api_usage,5) CREATOR(alert_card,6)
static void resize(void *ctx,const z3_rect *r){view *v=ctx;v->w=r->width;v->h=r->height;render(v);}
static void update(void *ctx,const z3_resource *r){view *v=ctx;v->quality=r?r->quality:Z3_UNAVAILABLE;if(r)snprintf(v->name,sizeof v->name,"%s",r->name);if(v->style==6){for(int i=0;i<4;i++){char k[32];snprintf(k,sizeof k,"severity_%s",keys[i]);const z3_value *x=get(r,k);v->severity[i]=x&&x->kind==Z3_V_INT&&x->as.i>=0&&x->as.i<=2?(int)x->as.i:-1;snprintf(k,sizeof k,"forecast_%s",keys[i]);x=get(r,k);v->forecast[i]=x&&x->kind==Z3_V_INT&&x->as.i==1?1:-1;}const z3_value *x=get(r,"health");v->health=x&&x->kind==Z3_V_INT&&x->as.i>=0&&x->as.i<=3?(int)x->as.i:-1;render(v);return;}for(int i=0;i<4;i++){char k[32];snprintf(k,sizeof k,"used_%s",keys[i]);const z3_value *p=get(r,k);v->value[i]=-1;if((v->quality==Z3_VALID||v->quality==Z3_STALE)&&p&&(p->kind==Z3_V_REAL||p->kind==Z3_V_INT)){double x=p->kind==Z3_V_REAL?p->as.real:(double)p->as.i;if(isfinite(x)&&x>=0&&x<=100)v->value[i]=x;}snprintf(k,sizeof k,"reset_%s",keys[i]);p=get(r,k);v->reset[i]=p&&p->kind==Z3_V_INT?p->as.i:0;if(v->reset[i]>0&&v->reset[i]<=time(NULL))v->value[i]=-1;}
 v->api_valid=0;const z3_value *fresh=get(r,"api_data_refreshed_at");if(fresh&&fresh->kind==Z3_V_INT&&fresh->as.i>0){const char *ak[]={"api_tokens_1d","api_tokens_7d","api_tokens_30d"};for(int i=0;i<3;i++){const z3_value *p=get(r,ak[i]);if(p&&p->kind==Z3_V_INT)format_count(p->as.i,v->api_text[i],sizeof v->api_text[i]);else tr_copy(v->api_text[i],sizeof v->api_text[i],"plugin.ai-plan-ui.value.na","无数据");}const z3_value *cost=get(r,"api_cost_usd_30d");if(cost&&(cost->kind==Z3_V_REAL||cost->kind==Z3_V_INT))snprintf(v->api_text[3],sizeof v->api_text[3],"$%.2f",cost->kind==Z3_V_REAL?cost->as.real:(double)cost->as.i);else tr_copy(v->api_text[3],sizeof v->api_text[3],"plugin.ai-plan-ui.value.na","无数据");v->api_valid=1;}else for(int i=0;i<4;i++)tr_copy(v->api_text[i],sizeof v->api_text[i],"plugin.ai-plan-ui.value.na","无数据");render(v);}
static void theme(void *ctx,const z3_theme *t){view *v=ctx;v->fg=rgb565(t->text);v->light=(((t->card>>11)&31)*299/31+((t->card>>5)&63)*587/63+(t->card&31)*114/31)>600;lv_obj_set_style_text_color(v->title,rgb565(t->text),0);lv_obj_set_style_text_color(v->status,rgb565(t->text),0);for(int i=0;i<4;i++)if(v->plot[i]){if(v->style==0||v->style==4){lv_obj_set_style_bg_color(v->plot[i],rgb565(t->disabled),LV_PART_MAIN);lv_obj_set_style_bg_color(v->plot[i],accent(v,i),LV_PART_INDICATOR);}else{lv_obj_set_style_arc_color(v->plot[i],rgb565(t->disabled),LV_PART_MAIN);lv_obj_set_style_arc_color(v->plot[i],accent(v,i),LV_PART_INDICATOR);}}render(v);}
static void visible(void *ctx,bool b){view *v=ctx;hide(v->root,!b);if(v->timer){if(b){lv_timer_resume(v->timer);render(v);}else lv_timer_pause(v->timer);}}
static void destroy(void *ctx){view *v=ctx;if(v->timer)lv_timer_delete(v->timer);lv_obj_delete(v->root);free(v);}
#include "derived_ui.inc"
#define FACT(id,fn) {Z3_SDK_V2,id,"lvgl9","ai_plan_usage",NULL,fn,resize,update,theme,visible,destroy}
static const z3_widget_factory factories[]={FACT("plan.bars",bars),FACT("plan.rings",rings),FACT("plan.gauges",gauges),FACT("plan.numbers",numbers),FACT("plan.columns",columns),FACT("plan.api_usage",api_usage),{Z3_SDK_V2,"plan.alerts","lvgl9","ai_plan_alert",NULL,alert_card,resize,update,theme,visible,destroy},{Z3_SDK_V2,"plan.history","lvgl9","ai_plan_history",NULL,history_card,derived_resize,derived_update,derived_theme,derived_visible,derived_destroy},{Z3_SDK_V2,"plan.overview","lvgl9","ai_plan_overview",NULL,overview_card,derived_resize,derived_update,derived_theme,derived_visible,derived_destroy}};
static const z3_widget_factory *at(uint32_t i){return i<9?&factories[i]:NULL;}
static const z3_ui_factory_plugin plugin={Z3_UI_FACTORY_PLUGIN_ABI,sizeof plugin,"ai-plan-ui","zero3-freelayout-host-v1",9,at};
Z3_UI_FACTORY_EXPORT const z3_ui_factory_plugin *z3_ui_factory_entry(void){return &plugin;}
Z3_UI_FACTORY_EXPORT int z3_ui_factory_metadata(uint32_t i,z3_widget_metadata *out){if(i>=9||!out)return Z3_INVALID;static const char *titles[]={"AI Plan Bars","AI Plan Rings","AI Plan Gauges","AI Plan Numbers","AI Plan Columns","Claude API Usage","AI Plan Alerts","AI Plan History","AI Plan Overview"};memset(out,0,sizeof *out);strcpy(out->title,titles[i]);strcpy(out->icon,"chart");strcpy(out->category,"AI Plan");out->regions=Z3_WIDGET_REGION_CONTENT;out->mount_kind=Z3_WIDGET_MOUNT_NATIVE;out->default_cols=i>=7?3:2;out->default_rows=i==8?4:i==7?3:2;return Z3_OK;}

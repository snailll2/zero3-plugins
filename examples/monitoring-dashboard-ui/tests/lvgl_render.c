#include <z3/ui_native_full.h>
#include <z3/lvgl_target_id.h>
#include <lvgl.h>

#include <assert.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

typedef struct {
    unsigned overlay1_slot,overlay2_slot,bound_slots,slot_reads[3],slot_history[3];
    lv_obj_t *card,*detail;
    z3n_full_host host;
    void *instance;
    z3n_timer_fn timer_cb;
    void *timer_instance;
    const char *title,*field,*unit,*overlay1,*overlay2;
    char color[8];
    const char *overlay1_color,*overlay2_color;
    const char *left_min,*left_max,*right_min,*right_max,*threshold_warning,*threshold_critical;
    unsigned chart,points,history_calls,field_calls,kind,time_window,time_scale;
    bool enabled,stale,missing,no_history,dual_axis,no_right_history;
    uint64_t revision;
    double current;
} mock_host;

static unsigned char frame[1024u * 600u * 4u];
static unsigned char rgb[1024u * 600u * 3u];
static unsigned frame_w=1024,frame_h=600,flushes;
static void flush_ready(lv_display_t *display,const lv_area_t *area,uint8_t *pixels)
{
    assert(area->x1==0 && area->y1==0 && area->x2==(int32_t)frame_w-1 && area->y2==(int32_t)frame_h-1);
    for(unsigned i=0;i<frame_w*frame_h;i++){
        rgb[3*i]=pixels[4*i+2];rgb[3*i+1]=pixels[4*i+1];rgb[3*i+2]=pixels[4*i];
    }
    ++flushes;
    lv_display_flush_ready(display);
}
static void capture(lv_display_t *display,const char *dir,const char *name)
{
    char path[512];snprintf(path,sizeof(path),"%s/%s.ppm",dir,name);
    unsigned before=flushes;
    lv_obj_invalidate(lv_screen_active());lv_refr_now(display);
    assert(flushes>before);
    FILE *f=fopen(path,"wb");assert(f);
    fprintf(f,"P6\n%u %u\n255\n",frame_w,frame_h);
    assert(fwrite(rgb,3,frame_w*frame_h,f)==frame_w*frame_h);assert(!fclose(f));
    printf("Captured actual LVGL framebuffer: %s (%ux%u)\n",path,frame_w,frame_h);
}
static void resize(lv_display_t *display,unsigned w,unsigned h){
    frame_w=w;frame_h=h;lv_display_set_resolution(display,w,h);
    lv_display_set_buffers(display,frame,NULL,sizeof(frame),LV_DISPLAY_RENDER_MODE_FULL);
}

static int mock_slot_state(void *context, uint32_t slot, z3n_state *out)
{
    mock_host *m=context; assert(slot<3);
    memset(out,0,sizeof(*out));if(slot>0&&slot>=m->bound_slots)return Z3N_NOT_FOUND;out->available=1;out->quality=m->stale?Z3N_STALE:Z3N_VALID;out->revision=100;
    return Z3N_OK;
}
static int mock_field_at(void *context,uint32_t slot,const char *field,z3n_value *out)
{
    mock_host *m=context; assert(slot<3);memset(out,0,sizeof(*out));if(slot>0&&slot>=m->bound_slots)return Z3N_NOT_FOUND; m->slot_reads[slot]++;
    if(!strcmp(field,"name")||!strcmp(field,"unit")){
        out->kind=Z3N_STRING;snprintf(out->as.text,sizeof(out->as.text),"%s",!strcmp(field,"name")?m->title:m->unit);return Z3N_OK;
    }
    assert(!strcmp(field,m->field)||(m->overlay1&&!strcmp(field,m->overlay1))||(m->overlay2&&!strcmp(field,m->overlay2)));++m->field_calls;
    if(m->missing)return Z3N_NOT_FOUND;
    out->kind=Z3N_REAL;out->as.real=slot? (slot==1?62.5:125.0):!strcmp(field,m->field)?m->current:!strcmp(field,"upload_mbps")?18.2:!strcmp(field,"temperature_c")?68.7:38.6;return Z3N_OK;
}
static int mock_timer(void *context,uint32_t period,z3n_timer_fn cb,void *inst)
{
    mock_host *m=context;assert(period==1000);m->timer_cb=cb;m->timer_instance=inst;return Z3N_OK;
}
static z3n_obj mock_detail_root(void *context){return ((mock_host*)context)->detail;}
static int mock_config_value(void *context,const char *key,z3n_value *out)
{
    mock_host *m=context;memset(out,0,sizeof(*out));
    if(!strcmp(key,"enabled")){out->kind=Z3N_BOOL;out->as.integer=m->enabled;}
    else if(!strcmp(key,"overlay_slots")){out->kind=Z3N_INT;out->as.integer=m->overlay1_slot+3*m->overlay2_slot;}
    else if(!strcmp(key,"dual_axis")){out->kind=Z3N_BOOL;out->as.integer=m->dual_axis;}
    else if(!strcmp(key,"color")){out->kind=Z3N_STRING;snprintf(out->as.text,sizeof(out->as.text),"%s",m->color);}
    else if(!strcmp(key,"overlay_1_color")||!strcmp(key,"overlay_2_color")){const char *v=!strcmp(key,"overlay_1_color")?m->overlay1_color:m->overlay2_color;if(!v)return Z3N_NOT_FOUND;out->kind=Z3N_STRING;snprintf(out->as.text,sizeof(out->as.text),"%s",v);}
    else if(!strcmp(key,"overlay_1")||!strcmp(key,"overlay_2")){const char *v=!strcmp(key,"overlay_1")?m->overlay1:m->overlay2;if(!v)return Z3N_NOT_FOUND;out->kind=Z3N_STRING;snprintf(out->as.text,sizeof(out->as.text),"%s",v);}
    else if(!strcmp(key,"title")||!strcmp(key,"field")){out->kind=Z3N_STRING;snprintf(out->as.text,sizeof(out->as.text),"%s",!strcmp(key,"title")?m->title:m->field);}
    else if(!strcmp(key,"chart")||!strcmp(key,"history_points")||!strcmp(key,"refresh_ms")||!strcmp(key,"time_window")){
        out->kind=Z3N_INT;out->as.integer=!strcmp(key,"chart")?m->chart:!strcmp(key,"history_points")?m->points:!strcmp(key,"time_window")?m->time_window:5000;
    }else if(!strcmp(key,"left_min")||!strcmp(key,"left_max")||!strcmp(key,"right_min")||!strcmp(key,"right_max")||!strcmp(key,"threshold_warning")||!strcmp(key,"threshold_critical")){
        const char *v=!strcmp(key,"left_min")?m->left_min:!strcmp(key,"left_max")?m->left_max:!strcmp(key,"right_min")?m->right_min:!strcmp(key,"right_max")?m->right_max:!strcmp(key,"threshold_warning")?m->threshold_warning:m->threshold_critical;
        if(!v)return Z3N_NOT_FOUND;
        out->kind=Z3N_STRING;snprintf(out->as.text,sizeof(out->as.text),"%s",v);
    }else return Z3N_NOT_FOUND;
    return Z3N_OK;
}
static int mock_config_state(void *context,z3n_state *out){mock_host *m=context;memset(out,0,sizeof(*out));out->available=1;out->quality=Z3N_VALID;out->revision=m->revision;return Z3N_OK;}
/* English catalog subset so the render assertions exercise the ABI 7
 * translate() path instead of the Chinese built-in fallbacks. */
static const char *mock_translate(void *context,const char *key,const char *fallback)
{
    (void)context;
    static const struct { const char *key, *text; } en[] = {
        {"plugin.monitoring-dashboard-ui.label.default","Metric"},
        {"plugin.monitoring-dashboard-ui.header.history","History"},
        {"plugin.monitoring-dashboard-ui.state.waiting","WAITING"},
        {"plugin.monitoring-dashboard-ui.state.live","LIVE"},
        {"plugin.monitoring-dashboard-ui.state.unbound","UNBOUND"},
        {"plugin.monitoring-dashboard-ui.state.stale","STALE"},
        {"plugin.monitoring-dashboard-ui.state.no_field","NO FIELD"},
        {"plugin.monitoring-dashboard-ui.state.no_data","NO DATA"},
        {"plugin.monitoring-dashboard-ui.state.offline","OFFLINE"},
        {"plugin.monitoring-dashboard-ui.state.bad_overlay","BAD OVERLAY"},
        {"plugin.monitoring-dashboard-ui.state.bad_field","BAD FIELD"},
        {"plugin.monitoring-dashboard-ui.state.disabled","Monitoring disabled"},
        {"plugin.monitoring-dashboard-ui.state.disabled_in_settings","Monitoring disabled in plugin settings"},
        {"plugin.monitoring-dashboard-ui.state.no_history","No history samples"},
        {"plugin.monitoring-dashboard-ui.state.recorder_disabled","History recorder disabled"},
        {"plugin.monitoring-dashboard-ui.state.field_not_recorded","Field not recorded"},
        {"plugin.monitoring-dashboard-ui.state.no_current","Current value unavailable"},
        {"plugin.monitoring-dashboard-ui.series.temp","Temp"},
        {"plugin.monitoring-dashboard-ui.series.power","Power"},
        {"plugin.monitoring-dashboard-ui.series.hidden","%s (hidden)"},
        {"plugin.monitoring-dashboard-ui.series.usage","Usage"},
        {"plugin.monitoring-dashboard-ui.series.temperature","Temperature"},
        {"plugin.monitoring-dashboard-ui.series.used","Used"},
        {"plugin.monitoring-dashboard-ui.series.download","Download"},
        {"plugin.monitoring-dashboard-ui.series.upload","Upload"},
        {"plugin.monitoring-dashboard-ui.series.core0","Core 0"},
        {"plugin.monitoring-dashboard-ui.series.core1","Core 1"},
        {"plugin.monitoring-dashboard-ui.range.cursor","Cursor +%.1fs | ~ nearest <=%llums | tap cursor to clear"},
        {"plugin.monitoring-dashboard-ui.range.gauge","Gauge 0 - %s%s%s"},
        {"plugin.monitoring-dashboard-ui.range.history_unavailable","History unavailable"},
        {"plugin.monitoring-dashboard-ui.range.scale","%llus | Scale %s - %s%s"},
        {"plugin.monitoring-dashboard-ui.range.binned"," | Binned"},
        {"plugin.monitoring-dashboard-ui.range.window"," | Window %s"},
        {"plugin.monitoring-dashboard-ui.range.thresholds"," | W %s C %s"},
        {"plugin.monitoring-dashboard-ui.range.invalid_options"," | Invalid options; auto"},
        {"plugin.monitoring-dashboard-ui.summary.points","%u pts"},
        {"plugin.monitoring-dashboard-ui.stats.minmax","min %s avg %s max %s"},
        {"plugin.monitoring-dashboard-ui.stats.primary_minmax","primary min %s avg %s max %s"},
        {"plugin.monitoring-dashboard-ui.stats.no_valid_history","No valid history"}
    };
    if (key) for (size_t i = 0; i < sizeof en / sizeof en[0]; i++)
        if (!strcmp(key, en[i].key)) return en[i].text;
    return fallback;
}
static int mock_history_read(void *context,uint32_t slot,const char *field,z3n_global_sample *samples,uint32_t cap,uint32_t *count)
{
    mock_host *m=context;assert(slot<3);assert(!strcmp(field,m->field)||(m->overlay1&&!strcmp(field,m->overlay1))||(m->overlay2&&!strcmp(field,m->overlay2)));++m->history_calls; m->slot_history[slot]++;
    if(slot>0&&slot>=m->bound_slots){*count=0;return Z3N_NOT_FOUND;}
    if(m->no_history||(m->no_right_history&&!strcmp(field,"temperature_c"))){*count=0;return Z3N_UNSUPPORTED;}
    unsigned n=cap<60?cap:60;
    for(unsigned i=0;i<n;++i){double t=i;double f=m->current;
        double v=m->kind==0?38+15*sin(t*.24)+8*sin(t*.91)+19*exp(-pow((t-40)/7,2)):
        m->kind==1?61+6*sin(t*.11)+3*cos(t*.44)+t*.12:
        m->kind==2?65+t*.12+2.4*sin(t*.19):
        m->kind==3?60+35*sin(t*.21)+30*cos(t*.53)+25:
        m->kind==4?12+5*sin(t*.3)+4*cos(t*.91):f+4*sin(t*.15)+2*cos(t*.61);
        if(slot)v=slot==1?62+8*sin(t*.24):125+15*cos(t*.18);
        else if(m->bound_slots>0&&!strcmp(field,"temperature_c"))v=56+8*sin(t*.22)+3*cos(t*.77);
        else if(strcmp(field,m->field))v=!strcmp(field,"upload_mbps")?18+8*sin(t*.33)+4*cos(t*.77):!strcmp(field,"temperature_c")?66+6*sin(t*.25):38+13*sin(t*.25);
        samples[i]=(z3n_global_sample){.time_ms=1000u*(i+1)*(m->time_scale?m->time_scale:1u)+(slot?slot*350u:strcmp(field,m->field)?450u:0u),.revision=100+i,.quality=Z3N_VALID,.valid=(i!=17),.value=v};
    }
    *count=n;return Z3N_OK;
}
static const z3n_full_plugin *plugin;
static z3n_config cfg(bool light,int w,int h,bool detail,unsigned color)
{
    z3n_config c={.width=w,.height=h,.detail=detail,.background=light?0xEDF2F7:0x101827,.card=light?0xFFFFFF:0x1A2A40,.text=light?0x1D2939:0xE6EEF8,.accent=color,.disabled=light?0x667085:0x879AB2};
    snprintf(c.locale,sizeof(c.locale),"en-US");return c;
}
static void update(mock_host *m){z3n_state state={.available=1,.quality=Z3N_VALID,.revision=100};plugin->base.update(m->instance,&state);}
static void mount(mock_host *m,lv_obj_t *screen)
{
    m->card=lv_obj_create(screen);m->detail=lv_obj_create(screen);assert(m->card&&m->detail);
    lv_obj_set_hidden(m->detail,true);lv_obj_set_pos(m->detail,0,0);
    z3n_full_host *h=&m->host;z3n_host *v1=&h->base;
    v1->abi=Z3N_ABI_FULL;v1->size=sizeof(*h);v1->context=m;v1->slot_state=mock_slot_state;v1->field_at=mock_field_at;v1->timer=mock_timer;v1->detail_root=mock_detail_root;v1->config_value=mock_config_value;v1->config_state=mock_config_state;v1->history_read=mock_history_read;v1->translate=mock_translate;
    assert(plugin->base.create(v1,m->card,&m->instance)==Z3N_OK);assert(m->instance&&m->timer_cb);
}
static void unmount(mock_host *m){plugin->base.destroy(m->instance);lv_obj_delete(m->card);lv_obj_delete(m->detail);}
static lv_obj_t *tile(mock_host *m){return lv_obj_get_child(m->card,2);}
static const char *value(mock_host *m){return lv_label_get_text(lv_obj_get_child(tile(m),1));}
static void layout(mock_host *m,int x,int y,int w,int h,bool light,unsigned color){snprintf(m->color,sizeof(m->color),"#%06X",color);z3n_config c=cfg(light,w,h,false,light?0x175CD3:0x4D9EFF);lv_obj_set_pos(m->card,x,y);plugin->base.configure(m->instance,&c);}
static lv_point_t pointer_pos;
static lv_indev_state_t pointer_state;
static void pointer_read(lv_indev_t *indev,lv_indev_data_t *data){(void)indev;data->point=pointer_pos;data->state=pointer_state;}
static void pointer_click(lv_indev_t *indev,int32_t x,int32_t y){pointer_pos=(lv_point_t){x,y};pointer_state=LV_INDEV_STATE_PRESSED;lv_indev_read(indev);pointer_state=LV_INDEV_STATE_RELEASED;lv_indev_read(indev);}
static void click_obj(lv_indev_t *indev,lv_obj_t *obj){lv_area_t a;lv_obj_get_coords(obj,&a);pointer_click(indev,(a.x1+a.x2)/2,(a.y1+a.y2)/2);}
int main(int argc,char **argv)
{
    assert(argc==3);lv_init();lv_display_t *display=lv_display_create(1024,600);assert(display);
    lv_display_set_color_format(display,LV_COLOR_FORMAT_XRGB8888);lv_display_set_flush_cb(display,flush_ready);resize(display,1024,600);
    void *module=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);if(!module){fprintf(stderr,"%s\n",dlerror());return 2;}
    void *symbol=dlsym(module,"z3_ui_native_entry_full");assert(symbol);
    const z3n_full_plugin *(*entry)(void)=NULL;memcpy(&entry,&symbol,sizeof(entry));plugin=entry();
    assert(plugin->base.abi==Z3N_ABI_FULL&&plugin->base.slot_count==3&&plugin->base.detail_tree==1);
    assert(plugin->shared_obj_create==lv_obj_create&&!strcmp(plugin->lvgl_build_id,Z3_LVGL_TARGET_BUILD_ID));
    lv_obj_t *screen=lv_screen_active();lv_obj_set_style_pad_all(screen,0,0);lv_obj_set_style_bg_color(screen,lv_color_hex(0x101827),0);
    mock_host m[6]={
        {.title="CPU Usage",.field="usage_percent",.unit="%",.chart=0,.current=42.5},
        {.title="GPU Temperature",.field="temperature_c",.unit="°C",.chart=4,.current=68.7},
        {.title="Memory Usage",.field="used_percent",.unit="%",.chart=2,.current=73},
        {.title="Network Download",.field="download_mbps",.unit="Mbps",.chart=1,.current=128.4},
        {.title="Network Upload",.field="upload_mbps",.unit="Mbps",.chart=3,.current=18.2},
        {.title="Disk Usage",.field="used_percent",.unit="%",.chart=5,.current=51}
    };
    unsigned colors[]={0x4D9EFF,0xE9A84A,0x39C98A,0x23C4D8,0xB59BFF,0xF0A64A};
    unsigned light_colors[]={0x175CD3,0x9C5B08,0x087443,0x087C87,0x6E43BA,0x9C5B08};
    for(unsigned i=0;i<6;++i){m[i].enabled=true;m[i].points=60;m[i].kind=i;m[i].revision=1;mount(&m[i],screen);layout(&m[i],12+(i%3)*336,12+(i/3)*294,328,282,false,colors[i]);update(&m[i]);assert(m[i].history_calls==1&&m[i].field_calls==1);}
    capture(display,argv[2],"monitor-single-six-1024x600");
    assert(!strcmp(value(&m[0]),"42.5")&&!strcmp(value(&m[3]),"128.4")&&!strcmp(value(&m[4]),"18.2"));
    /* Reconfigure one card only: no cross-instance query or value mutation. */
    m[3].current=155.5;update(&m[3]);assert(m[3].history_calls==1&&!strcmp(value(&m[3]),"155.5")&&!strcmp(value(&m[4]),"18.2"));
    for(unsigned n=0;n<5;n++)m[3].timer_cb(m[3].timer_instance);
    assert(m[3].history_calls==2&&m[4].history_calls==1);
    lv_obj_set_style_bg_color(screen,lv_color_hex(0xEDF2F7),0);
    for(unsigned i=0;i<6;i++){layout(&m[i],12+(i%3)*336,12+(i/3)*294,328,282,true,light_colors[i]);update(&m[i]);}
    capture(display,argv[2],"monitor-single-six-light-1024x600");
    resize(display,480,480);lv_obj_set_style_bg_color(screen,lv_color_hex(0x101827),0);
    for(unsigned i=0;i<6;i++){lv_obj_set_hidden(m[i].card,i>=4);layout(&m[i],8+(i%2)*236,8+(i/2)*236,228,228,false,colors[i]);update(&m[i]);}
    capture(display,argv[2],"monitor-single-four-480x480");
    /* Separate detail view of one instance, range button only affects it. */
    for(unsigned i=0;i<6;i++)lv_obj_set_hidden(m[i].card,true);
    lv_obj_set_hidden(m[0].detail,false);z3n_config c=cfg(false,480,480,true,colors[0]);plugin->base.configure(m[0].instance,&c);update(&m[0]);
    lv_obj_t *button=lv_obj_get_child(m[0].detail,3);assert(button&&strstr(lv_label_get_text(button),"60 pts"));
    capture(display,argv[2],"monitor-single-detail-480x480");
    unsigned before=m[0].history_calls,other=m[1].history_calls;
    assert(lv_obj_send_event(button,LV_EVENT_CLICKED,NULL)==LV_RESULT_OK);assert(strstr(lv_label_get_text(button),"120 pts"));m[0].timer_cb(m[0].timer_instance);assert(m[0].history_calls==before+1&&m[1].history_calls==other);
    /* Invalid CSV is not a valid field: no numeric read, no history read, old values cleared. */
    m[0].field="usage_percent,core0_percent";m[0].revision++;before=m[0].history_calls;unsigned reads=m[0].field_calls;update(&m[0]);assert(m[0].history_calls==before&&m[0].field_calls==reads&&!strcmp(value(&m[0]),"--"));
    capture(display,argv[2],"monitor-single-invalid-field-480x480");
    m[0].field="core0_percent";m[0].current=31;m[0].revision++;update(&m[0]);assert(!strcmp(value(&m[0]),"31")&&m[0].history_calls==before+1);
    m[0].stale=true;update(&m[0]);assert(!strcmp(value(&m[0]),"--"));
    m[0].stale=false;m[0].missing=true;update(&m[0]);assert(!strcmp(value(&m[0]),"--"));
    m[0].enabled=false;update(&m[0]);assert(lv_obj_is_hidden(tile(&m[0])));m[0].enabled=true;m[0].missing=false;update(&m[0]);assert(!lv_obj_is_hidden(tile(&m[0])));
    lv_obj_set_hidden(m[0].detail,true);lv_obj_set_hidden(m[0].card,false);resize(display,320,240);layout(&m[0],0,0,320,240,false,colors[0]);update(&m[0]);capture(display,argv[2],"monitor-single-card-320x240");
    /* One instance, one chart, independently sampled overlay fields. */
    lv_obj_set_hidden(m[0].card,true);resize(display,1024,600);
    m[3].title="Network traffic";m[3].current=128.4;m[3].chart=0;m[3].overlay1="upload_mbps";m[3].overlay2="peak_mbps";m[3].revision++;
    lv_obj_set_hidden(m[3].card,false);layout(&m[3],12,12,1000,576,false,colors[3]);
    before=m[3].history_calls;reads=m[3].field_calls;update(&m[3]);assert(m[3].history_calls==before+3&&m[3].field_calls==reads+3);assert(!strcmp(value(&m[3]),"128.4"));
    capture(display,argv[2],"monitor-overlay-line-1024x600");
    m[3].chart=1;m[3].revision++;update(&m[3]);capture(display,argv[2],"monitor-overlay-bar-1024x600");
    m[3].chart=2;m[3].revision++;update(&m[3]);capture(display,argv[2],"monitor-overlay-area-1024x600");
    m[3].chart=3;m[3].revision++;update(&m[3]);capture(display,argv[2],"monitor-overlay-scatter-1024x600");
    lv_obj_set_hidden(m[3].card,true);lv_obj_set_hidden(m[3].detail,false);resize(display,480,480);c=cfg(false,480,480,true,colors[3]);plugin->base.configure(m[3].instance,&c);m[3].chart=0;m[3].revision++;update(&m[3]);capture(display,argv[2],"monitor-overlay-detail-480x480");
    /* Color-only changes preserve layout, no data fetch when revision unchanged. */
    m[3].overlay1_color="#D95DFF";m[3].overlay2_color="#F7CF62";before=m[3].history_calls;update(&m[3]);assert(m[3].history_calls==before);
    lv_obj_t *dt=lv_obj_get_child(m[3].detail,2),*plot=lv_obj_get_child(dt,4),*l0=lv_obj_get_child(dt,7),*l1=lv_obj_get_child(dt,8),*l2=lv_obj_get_child(dt,9),*range=lv_obj_get_child(dt,12);
    assert(lv_color_to_u32(lv_obj_get_style_text_color(l1,0))==lv_color_to_u32(lv_color_hex(0xD95DFF)));
    assert(lv_color_to_u32(lv_obj_get_style_text_color(l2,0))==lv_color_to_u32(lv_color_hex(0xF7CF62)));
    capture(display,argv[2],"monitor-v22-colors-480x480");
    lv_indev_t *indev=lv_indev_create();assert(indev);lv_indev_set_type(indev,LV_INDEV_TYPE_POINTER);lv_indev_set_read_cb(indev,pointer_read);lv_indev_set_display(indev,display);
    click_obj(indev,l1);assert(strstr(lv_label_get_text(l1),"hidden"));assert(m[3].history_calls==before);
    capture(display,argv[2],"monitor-v22-hidden-480x480");
    click_obj(indev,l0);assert(strstr(lv_label_get_text(l0),"hidden"));click_obj(indev,l2);assert(!strstr(lv_label_get_text(l2),"hidden"));
    click_obj(indev,l0);click_obj(indev,l1);assert(!strstr(lv_label_get_text(l0),"hidden")&&!strstr(lv_label_get_text(l1),"hidden"));
    lv_area_t a;lv_obj_get_coords(plot,&a);int32_t x=a.x1+4+(int32_t)((double)(a.x2-a.x1-8)*17.0/59.45+0.5),y=(a.y1+a.y2)/2;
    pointer_click(indev,x,y);assert(strstr(lv_label_get_text(range),"Cursor"));assert(strstr(lv_label_get_text(l0),"--")); /* invalid record at t+17s */
    capture(display,argv[2],"monitor-v22-gap-cursor-480x480");
    x=a.x1+4+(int32_t)((double)(a.x2-a.x1-8)*29.0/59.45+0.5);pointer_click(indev,x,y);assert(strstr(lv_label_get_text(range),"Cursor"));assert(!strstr(lv_label_get_text(l0),"--"));assert(strstr(lv_label_get_text(l1),"~"));
    capture(display,argv[2],"monitor-v22-cursor-480x480");
    update(&m[3]);assert(strstr(lv_label_get_text(range),"Cursor"));pointer_click(indev,x,y);assert(!strstr(lv_label_get_text(range),"Cursor"));
    m[3].overlay1="-";m[3].revision++;update(&m[3]);assert(lv_color_to_u32(lv_obj_get_style_text_color(l1,0))==lv_color_to_u32(lv_color_hex(0xF7CF62)));
    m[3].overlay1="upload_mbps";m[3].revision++;update(&m[3]);assert(lv_color_to_u32(lv_obj_get_style_text_color(l1,0))==lv_color_to_u32(lv_color_hex(0xD95DFF)));
    lv_indev_delete(indev);
    m[3].overlay2="temperature_c";m[3].revision++;before=m[3].history_calls;reads=m[3].field_calls;update(&m[3]);assert(m[3].history_calls==before&&m[3].field_calls==reads&&!strcmp(value(&m[3]),"--"));capture(display,argv[2],"monitor-overlay-invalid-480x480");
    m[3].overlay2="download_mbps";m[3].revision++;update(&m[3]);assert(m[3].history_calls==before&&!strcmp(value(&m[3]),"--"));
    m[3].overlay2="temperature_c";m[3].dual_axis=true;m[3].revision++;update(&m[3]);
    assert(m[3].history_calls==before+3&&!strcmp(value(&m[3]),"128.4"));assert(strstr(lv_label_get_text(range),"L ")&&strstr(lv_label_get_text(range),"R "));assert(strstr(lv_label_get_text(l2),"R Temperature"));
    capture(display,argv[2],"monitor-v23-dual-axis-480x480");
    indev=lv_indev_create();assert(indev);lv_indev_set_type(indev,LV_INDEV_TYPE_POINTER);lv_indev_set_read_cb(indev,pointer_read);lv_indev_set_display(indev,display);
    lv_obj_get_coords(plot,&a);x=a.x1+44+(int32_t)((double)(a.x2-a.x1-88)*29.0/59.45+0.5);y=(a.y1+a.y2)/2;
    pointer_click(indev,x,y);assert(strstr(lv_label_get_text(range),"Cursor")&&strstr(lv_label_get_text(l2),"R Temperature")&&strstr(lv_label_get_text(l2),"~"));capture(display,argv[2],"monitor-v23-dual-cursor-480x480");pointer_click(indev,x,y);lv_indev_delete(indev);
    m[3].no_right_history=true;m[3].revision++;update(&m[3]);assert(strstr(lv_label_get_text(range),"R --"));capture(display,argv[2],"monitor-v23-right-missing-480x480");m[3].no_right_history=false;m[3].revision++;
    lv_obj_set_hidden(m[3].detail,true);lv_obj_set_hidden(m[3].card,false);resize(display,1024,600);layout(&m[3],12,12,1000,576,false,colors[3]);update(&m[3]);capture(display,argv[2],"monitor-v23-dual-axis-1024x600");
    m[3].chart=1;m[3].revision++;update(&m[3]);capture(display,argv[2],"monitor-v23-dual-bar-1024x600");m[3].chart=0;m[3].revision++;

    m[3].overlay1="power_w";m[3].revision++;before=m[3].history_calls;update(&m[3]);assert(m[3].history_calls==before&&!strcmp(value(&m[3]),"--"));
    m[3].overlay1="upload_mbps";m[3].chart=4;m[3].revision++;update(&m[3]);assert(m[3].history_calls==before+1&&!strcmp(value(&m[3]),"128.4"));
    /* Three distinct resource bindings, including identical field names in two slots. */
    m[3].title="Cross-resource monitoring";m[3].field="temperature_c";m[3].current=58;m[3].overlay1="temperature_c";m[3].overlay2="power_w";m[3].chart=0;m[3].overlay1_slot=1;m[3].overlay2_slot=2;m[3].bound_slots=3;m[3].revision++;
    unsigned h1=m[3].slot_history[1],h2=m[3].slot_history[2];update(&m[3]);assert(m[3].slot_history[1]==h1+1&&m[3].slot_history[2]==h2+1);assert(!strcmp(value(&m[3]),"58"));
    capture(display,argv[2],"monitor-v24-cross-resource-1024x600");
    lv_obj_set_hidden(m[3].card,true);lv_obj_set_hidden(m[3].detail,false);resize(display,480,480);c=cfg(false,480,480,true,colors[3]);plugin->base.configure(m[3].instance,&c);update(&m[3]);assert(strstr(lv_label_get_text(l1),"S2")&&strstr(lv_label_get_text(l2),"S3"));capture(display,argv[2],"monitor-v24-cross-resource-480x480");
    m[3].bound_slots=2;m[3].revision++;update(&m[3]);assert(strstr(lv_label_get_text(l2),"--"));capture(display,argv[2],"monitor-v24-unbound-480x480");
    m[3].overlay1_slot=0;m[3].revision++;before=m[3].history_calls;update(&m[3]);assert(m[3].history_calls==before&&!strcmp(value(&m[3]),"--"));
    /* V2.5: bounded common history window, independent fixed axes and primary thresholds. */
    lv_obj_set_hidden(m[3].detail,true);lv_obj_set_hidden(m[3].card,false);resize(display,1024,600);layout(&m[3],12,12,1000,576,false,colors[3]);
    m[3].chart=0;m[3].overlay1_slot=1;m[3].bound_slots=3;m[3].current=72.0;m[3].time_window=300;m[3].time_scale=20;
    m[3].left_min="0";m[3].left_max="100";m[3].right_min="0";m[3].right_max="200";
    m[3].threshold_warning="70";m[3].threshold_critical="85";m[3].revision++;
    update(&m[3]);assert(strstr(lv_label_get_text(range),"L 0-100")&&strstr(lv_label_get_text(range),"R 0-200"));assert(strstr(lv_label_get_text(range),"Window 5m"));
    lv_obj_t *card_value=lv_obj_get_child(tile(&m[3]),1);assert(lv_color_to_u32(lv_obj_get_style_text_color(card_value,0))==lv_color_to_u32(lv_color_hex(0xE9A84A)));
    capture(display,argv[2],"monitor-v25-fixed-dual-axis-threshold-1024x600");
    m[3].current=90.0;update(&m[3]);assert(lv_color_to_u32(lv_obj_get_style_text_color(card_value,0))==lv_color_to_u32(lv_color_hex(0xF87171)));
    capture(display,argv[2],"monitor-v25-critical-threshold-1024x600");
    /* Invalid fixed range rejects all advanced options and safely returns to auto. */
    m[3].left_min="100";m[3].left_max="0";m[3].revision++;update(&m[3]);assert(strstr(lv_label_get_text(range),"Invalid options; auto"));assert(!strstr(lv_label_get_text(range),"Window 5m"));
    capture(display,argv[2],"monitor-v25-invalid-range-fallback-1024x600");
    /* A lone threshold is allowed; reversed warning/critical thresholds are rejected. */
    m[3].left_min="auto";m[3].left_max="auto";m[3].threshold_warning="90";m[3].threshold_critical="70";m[3].revision++;update(&m[3]);assert(strstr(lv_label_get_text(range),"Invalid options; auto"));
    m[3].left_min="0";m[3].left_max="100";m[3].right_min="0";m[3].right_max="200";m[3].threshold_warning="70";m[3].threshold_critical="85";m[3].time_window=900;m[3].time_scale=20;m[3].current=72;
    lv_obj_set_hidden(m[3].card,true);lv_obj_set_hidden(m[3].detail,false);resize(display,480,480);c=cfg(false,480,480,true,colors[3]);plugin->base.configure(m[3].instance,&c);m[3].revision++;update(&m[3]);
    assert(strstr(lv_label_get_text(range),"Window 15m"));capture(display,argv[2],"monitor-v25-detail-threshold-cursor-480x480");
    m[3].left_min=m[3].left_max=m[3].right_min=m[3].right_max=NULL;m[3].threshold_warning=m[3].threshold_critical=NULL;m[3].time_window=0;m[3].time_scale=1;
    for(unsigned i=0;i<6;i++)unmount(&m[i]);
    lv_display_delete(display);dlclose(module);
    puts("PASS six isolated single-field native instances, charts, framebuffer, range, invalid field, lifecycle");return 0;
}

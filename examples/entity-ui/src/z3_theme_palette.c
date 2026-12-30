#include "z3_theme_palette.h"
#include "yyjson.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static z3_theme_palette_t g_theme;
static int g_ready;

static void message(char *out,size_t n,const char *text){
    if(out && n) snprintf(out,n,"%s",text?text:"invalid theme");
}
/* The applied resource-package theme, installed by the UI process after it
 * fetched the signed descriptor from Core. No filesystem access here. */
static struct{char key[96];z3_theme_palette_t palette;bool ready;} g_resource;
int z3_theme_resource_install(const char *key,const char *json,size_t length,
                               char *error,size_t error_size){
    if(!key||!*key||strlen(key)>=sizeof g_resource.key){
        message(error,error_size,"resource theme key invalid");return -1;
    }
    z3_theme_palette_t p;
    if(z3_theme_parse_json(json,length,&p,error,error_size)){
        z3_theme_resource_reset();
        return -1;
    }
    snprintf(g_resource.key,sizeof g_resource.key,"%s",key);
    g_resource.palette=p;
    g_resource.ready=true;
    return 0;
}
void z3_theme_resource_reset(void){
    memset(&g_resource,0,sizeof g_resource);
}
const char *z3_theme_resource_key(void){
    return g_resource.ready?g_resource.key:NULL;
}
static int hex(const char *s,uint32_t *rgb){
    if(!s || strlen(s)!=7 || s[0]!='#')return -1;
    uint32_t value=0;
    for(int i=1;i<7;i++){
        char c=s[i];
        int v=(c>='0'&&c<='9')?c-'0':
              (c>='a'&&c<='f')?c-'a'+10:
              (c>='A'&&c<='F')?c-'A'+10:-1;
        if(v<0)return -1;
        value=(value<<4)|(unsigned)v;
    }
    *rgb=value;return 0;
}
static void init_preset(z3_theme_palette_t*t,const char*id,int dark,
                        uint32_t bg,uint32_t card,uint32_t alt,uint32_t border,
                        uint32_t ink,uint32_t muted,uint32_t accent,uint32_t accent_fg,
                        uint32_t tint,uint32_t off,uint32_t success,uint32_t warning,
                        uint32_t error){
    memset(t,0,sizeof *t);
    snprintf(t->id,sizeof t->id,"%s",id);
    snprintf(t->name,sizeof t->name,"%s",id);
    t->dark=dark;t->background=bg;t->card=card;t->card_alt=alt;t->border=border;
    t->surface=card;t->ink=ink;t->muted=muted;t->accent=accent;t->accent_fg=accent_fg;
    t->active_tint=tint;t->switch_off=off;
    t->success=success;t->warning=warning;t->error=error;t->offline=muted;
    t->control_bg=alt;t->control_fg=ink;
    t->card_radius=16;t->control_radius=10;t->border_width=1;
    t->shadow_width=0;t->duration_ms=180;
}
static int preset_builtin(const char *id,z3_theme_palette_t*out);
int z3_theme_preset(const char *id,z3_theme_palette_t*out){
    /* A resource-package theme shadows the builtin of the same id only when
     * the caller asks for the exact installed assets key. */
    if(id&&g_resource.ready&&out&&!strcmp(id,g_resource.key)){
        *out=g_resource.palette;
        return 0;
    }
    return preset_builtin(id,out);
}
static int preset_builtin(const char *id,z3_theme_palette_t*out){
    if(!id || !out)return -1;
    if(!strcmp(id,"dark")) {
        init_preset(out,"dark",1,0x101821,0x192532,0x223243,0x304051,
            0xECF2F8,0x9AAEC1,0x66D3FF,0x0B2437,0x153C52,0x33475A,
            0x72D4A6,0xE7BB6D,0xF59393);
    }else if(!strcmp(id,"light")) {
        init_preset(out,"light",0,0xF2F5F9,0xFFFFFF,0xEDF3FA,0xD6E0EB,
            0x1E3043,0x667C91,0x3D7FFF,0xFFFFFF,0xE5EFFF,0xE5EBF2,
            0x238258,0x97661C,0xBD4141);
    }else if(!strcmp(id,"mint")) {
        init_preset(out,"mint",0,0xEFF9F6,0xFFFFFF,0xE3F4EF,0xCCE7DE,
            0x193B36,0x5D807A,0x06AD98,0xFFFFFF,0xD1F3EA,0xC5DCD5,
            0x14875E,0xA06C20,0xBE4F59);
    }else if(!strcmp(id,"warm")) {
        init_preset(out,"warm",0,0xFAF7F0,0xFFFEFA,0xF5EEE2,0xE7DAC8,
            0x42382F,0x8B7968,0xC88939,0xFFFFFF,0xF8EBD2,0xE4D7C7,
            0x4A855B,0xA87225,0xB95443);
    }else return -1;
    return 0;
}
int z3_theme_validate(const z3_theme_palette_t*t){
    if(!t||!t->id[0]||t->dark<0||t->dark>1||t->domain_count>Z3_THEME_DOMAIN_LIMIT)
        return -1;
    if(t->card_radius>48||t->control_radius>48||t->border_width>6||
       t->shadow_width>24||t->duration_ms>3000)return -1;
    return 0;
}
uint32_t z3_theme_domain_color(const z3_theme_palette_t *t,const char *domain){
    if(!t)return 0;
    if(domain)for(unsigned i=0;i<t->domain_count;i++)
        if(!strcmp(domain,t->domain[i].name))return t->domain[i].rgb;
    return t->accent;
}
static int string_field(yyjson_val *obj,const char *key,char *dst,size_t cap){
    yyjson_val *v=yyjson_obj_get(obj,key);
    if(!v)return 0;
    if(!yyjson_is_str(v))return -1;
    const char *s=yyjson_get_str(v);
    size_t n=strlen(s);
    if(!n||n>=cap)return -1;
    memcpy(dst,s,n+1);return 0;
}
static int colors(yyjson_val *obj,z3_theme_palette_t *t){
    struct item{const char *name;uint32_t *dest;} a[]={
        {"background",&t->background},{"card",&t->card},
        {"surface",&t->surface},
        {"card_alt",&t->card_alt},{"panel2",&t->card_alt},
        {"soft",&t->card_alt},{"line",&t->border},
        {"border",&t->border},{"ink",&t->ink},
        /* Resource-package V1 generic names. */
        {"text",&t->ink},{"text_muted",&t->muted},
        {"muted",&t->muted},
        {"accent",&t->accent},{"accent_fg",&t->accent_fg},
        {"active_tint",&t->active_tint},{"switch_off",&t->switch_off},
        {"success",&t->success},{"warning",&t->warning},
        {"error",&t->error},{"danger",&t->error},
        {"offline",&t->offline},
        {"control_bg",&t->control_bg},
        {"control_fg",&t->control_fg}
    };
    for(size_t i=0;i<sizeof(a)/sizeof(a[0]);i++){
        yyjson_val *v=yyjson_obj_get(obj,a[i].name);
        if(!v)continue;
        if(!yyjson_is_str(v)||hex(yyjson_get_str(v),a[i].dest))return -1;
    }
    return 0;
}
static int metric(yyjson_val *obj,const char *key,unsigned min,unsigned max,
                  unsigned *out){
    yyjson_val*v=yyjson_obj_get(obj,key);
    if(!v)return 0;
    if(!yyjson_is_uint(v))return -1;
    unsigned long long x=yyjson_get_uint(v);
    if(x<min||x>max)return -1;
    *out=(unsigned)x;return 0;
}
int z3_theme_parse_json(const char *json,size_t length,
                         z3_theme_palette_t *out,char *error,size_t error_size){
    if(!json||!out||!length||length>65536){message(error,error_size,"theme JSON length invalid");return -1;}
    yyjson_read_err yerr={0};
    yyjson_doc*doc=yyjson_read_opts((char*)json,length,0,NULL,&yerr);
    if(!doc){message(error,error_size,"invalid JSON syntax");return -1;}
    yyjson_val *root=yyjson_doc_get_root(doc);
    if(!yyjson_is_obj(root)){message(error,error_size,"theme must be object");goto bad;}
    yyjson_val *ext=yyjson_obj_get(root,"extends");
    yyjson_val *v1base=yyjson_obj_get(root,"base");
    if(ext&&v1base){message(error,error_size,"extends and base are exclusive");goto bad;}
    yyjson_val *chosen=ext?ext:v1base;
    const char *base=chosen?yyjson_get_str(chosen):"light";
    z3_theme_palette_t t;
    /* Base presets only: the resource slot must not resolve recursively. */
    if((chosen&&!yyjson_is_str(chosen))||preset_builtin(base,&t)){
        message(error,error_size,"unknown preset in extends");goto bad;
    }
    yyjson_val *version=yyjson_obj_get(root,"version");
    if(version && (!yyjson_is_uint(version)||yyjson_get_uint(version)!=1)){
        message(error,error_size,"unsupported theme version");goto bad;
    }
    if(string_field(root,"id",t.id,sizeof t.id)||string_field(root,"name",t.name,sizeof t.name)){
        message(error,error_size,"id/name invalid or too long");goto bad;
    }
    yyjson_val *is_dark=yyjson_obj_get(root,"dark");
    if(is_dark){if(!yyjson_is_bool(is_dark)){message(error,error_size,"dark must be boolean");goto bad;}
        t.dark=yyjson_get_bool(is_dark)?1:0;}
    /* Editor format uses "tokens"; resource packages use "colors". */
    yyjson_val *tok=yyjson_obj_get(root,"tokens");
    if(tok){if(!yyjson_is_obj(tok)||colors(tok,&t)){message(error,error_size,"invalid color token (expected #RRGGBB)");goto bad;}}
    yyjson_val *v1colors=yyjson_obj_get(root,"colors");
    if(v1colors){if(!yyjson_is_obj(v1colors)||colors(v1colors,&t)){message(error,error_size,"invalid color token (expected #RRGGBB)");goto bad;}
        /* V1 has one panel color: the generic surface drives cards too. */
        if(!tok)t.card=t.surface;}
    yyjson_val *metrics=yyjson_obj_get(root,"metrics");
    if(metrics){
        if(!yyjson_is_obj(metrics)){message(error,error_size,"metrics must be object");goto bad;}
        unsigned x=t.card_radius;
        if(metric(metrics,"card_radius",0,48,&x))goto bad_metrics;
        t.card_radius=x;
        x=t.control_radius;
        if(metric(metrics,"control_radius",0,48,&x))goto bad_metrics;
        t.control_radius=x;
        /* Resource-package V1: one radius for both card and control shapes. */
        if(yyjson_obj_get(metrics,"radius")){
            if(metric(metrics,"radius",0,48,&x))goto bad_metrics;
            t.card_radius=x;t.control_radius=x;
        }
        x=t.border_width;
        if(metric(metrics,"border_width",0,6,&x))goto bad_metrics;
        t.border_width=x;
        x=t.shadow_width;
        if(metric(metrics,"shadow_width",0,24,&x))goto bad_metrics;
        t.shadow_width=x;
    }
    yyjson_val *anim=yyjson_obj_get(root,"animations");
    if(anim){
        if(!yyjson_is_obj(anim)){message(error,error_size,"animations must be object");goto bad;}
        unsigned x=t.duration_ms;
        if(metric(anim,"duration_ms",0,3000,&x)){message(error,error_size,"animation duration invalid");goto bad;}
        t.duration_ms=x;
        yyjson_val *reduce=yyjson_obj_get(anim,"reduce_motion");
        if(reduce){if(!yyjson_is_bool(reduce)){message(error,error_size,"reduce_motion must be boolean");goto bad;}
            t.reduce_motion=yyjson_get_bool(reduce);}
    }
    yyjson_val *domains=yyjson_obj_get(root,"domain_accents");
    if(domains){
        if(!yyjson_is_obj(domains)){message(error,error_size,"domain_accents must be object");goto bad;}
        yyjson_obj_iter it=yyjson_obj_iter_with(domains);
        yyjson_val *key;
        while((key=yyjson_obj_iter_next(&it))){
            const char *k=yyjson_get_str(key);
            yyjson_val *v=yyjson_obj_iter_get_val(key);
            if(!k||!v||!yyjson_is_str(v)||t.domain_count>=Z3_THEME_DOMAIN_LIMIT ||
                strlen(k)>=sizeof t.domain[0].name || strlen(k)==0){
                message(error,error_size,"invalid domain accent entry");goto bad;
            }
            for(const char *p=k;*p;p++)if(!((*p>='a'&&*p<='z')||*p=='_')){
                message(error,error_size,"invalid domain name");goto bad;
            }
            uint32_t rgb;
            if(hex(yyjson_get_str(v),&rgb)){message(error,error_size,"domain color invalid");goto bad;}
            for(unsigned i=0;i<t.domain_count;i++)if(!strcmp(t.domain[i].name,k)){
                message(error,error_size,"duplicate domain");goto bad;
            }
            z3_theme_domain_accent_t *d=&t.domain[t.domain_count++];
            snprintf(d->name,sizeof d->name,"%s",k);d->rgb=rgb;
        }
    }
    if(z3_theme_validate(&t)){message(error,error_size,"theme values invalid");goto bad;}
    *out=t;
    yyjson_doc_free(doc);
    message(error,error_size,"");
    return 0;
bad_metrics:
    message(error,error_size,"metrics out of range");
bad:
    yyjson_doc_free(doc);
    return -1;
}
int z3_theme_load_file(const char *path,z3_theme_palette_t *out,
                        char *error,size_t error_size){
    if(!path||!out){message(error,error_size,"missing path/out");return -1;}
    struct stat st;
    if(stat(path,&st)||!S_ISREG(st.st_mode)||st.st_size<=0||st.st_size>65536){
        message(error,error_size,"theme file missing/invalid/too large");return -1;
    }
    FILE*f=fopen(path,"rb");
    if(!f){message(error,error_size,"cannot open theme file");return -1;}
    char *buf=malloc((size_t)st.st_size+1);
    if(!buf){fclose(f);message(error,error_size,"out of memory");return -1;}
    size_t n=fread(buf,1,(size_t)st.st_size,f);
    fclose(f);buf[n]=0;
    int rc=n==(size_t)st.st_size?
        z3_theme_parse_json(buf,n,out,error,error_size):-1;
    if(n!=(size_t)st.st_size)message(error,error_size,"short theme file read");
    free(buf);return rc;
}
const z3_theme_palette_t *z3_theme_current(void){
    if(!g_ready){z3_theme_preset("dark",&g_theme);g_ready=1;}
    return &g_theme;
}
void z3_theme_install(const z3_theme_palette_t *palette){
    if(z3_theme_validate(palette))return;
    g_theme=*palette;g_ready=1;
}

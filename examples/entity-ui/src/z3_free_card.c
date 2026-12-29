#include "z3_free_card.h"
#include "z3_card_header_layout.h"
#include "yyjson.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static void error(char *dst,size_t cap,const char *why){if(dst&&cap)snprintf(dst,cap,"%s",why);}
static int copy(char *dst,size_t cap, yyjson_val *v){
    if(!v)return 0;
    if(!yyjson_is_str(v))return -1;
    size_t len=yyjson_get_len(v);
    if(len>=cap)return -1;
    memcpy(dst, yyjson_get_str(v),len);dst[len]=0;return 0;
}
static double number(yyjson_val *obj,const char *key,double def){
    yyjson_val *v=yyjson_obj_get(obj,key);
    return v&&yyjson_is_num(v)?yyjson_get_num(v):def;
}
static int integer(yyjson_val *obj,const char *key,int def,int lo,int hi){
    double n=number(obj,key,def);
    return isfinite(n)&&n>=lo&&n<=hi&&n==(int)n?(int)n:-1;
}
static int widget_type(const char *s){
    static const char *names[]={"icon","title","status","power","value","stepper",
        "slider","segmented","button","text","fan","curtain"};
    if(!s)return -1;
    for(int i=0;i<12;i++)if(strcmp(s,names[i])==0)return i;
    return -1;
}
static int parse_card(yyjson_val *v,z3_free_card_t *dst){
    if(!yyjson_is_obj(v))return -1;
    yyjson_val *grid=yyjson_obj_get(v,"grid");
    yyjson_val *size=yyjson_is_obj(grid)?grid:v;
    dst->cols=integer(size,"cols",20,1,100);
    dst->rows=integer(size,"rows",20,1,100);
    if(dst->cols<1||dst->rows<1)return -1;
    if(copy(dst->domain,sizeof(dst->domain),yyjson_obj_get(v,"domain"))||
       copy(dst->name,sizeof(dst->name),yyjson_obj_get(v,"name"))||
       copy(dst->entity_id,sizeof(dst->entity_id),yyjson_obj_get(v,"entityId"))||
       copy(dst->icon,sizeof(dst->icon),yyjson_obj_get(v,"icon"))||
       copy(dst->align,sizeof(dst->align),yyjson_obj_get(v,"align")))return -1;
    yyjson_val *on=yyjson_obj_get(v,"on");
    dst->is_on=(!on||!yyjson_is_bool(on))?1:yyjson_get_bool(on);
    yyjson_val *elements=yyjson_obj_get(v,"elements");
    if(!yyjson_is_arr(elements))return -1;
    size_t count=yyjson_arr_size(elements);
    if(count>Z3_FREE_MAX_ITEMS)return -1;
    for(size_t i=0;i<count;i++){
        yyjson_val *src=yyjson_arr_get(elements,i);
        if(!yyjson_is_obj(src))return -1;
        z3_free_item_meta_t *m=&dst->meta[i];
        ha_fl_item_t *e=&dst->elements[i];
        yyjson_val *kind=yyjson_obj_get(src,"type");
        int type=widget_type(kind&&yyjson_is_str(kind)?yyjson_get_str(kind):NULL);
        /* The existing Studio colour picker is a button opening a capability-driven
         * modal, not a new primitive renderer type. Only the canonical light
         * control is accepted; other unimplemented Studio types remain invalid. */
        if(type<0&&yyjson_is_str(kind)&&!strcmp(yyjson_get_str(kind),"color")&&
           !strcmp(dst->domain,"light")&&yyjson_is_str(yyjson_obj_get(src,"id"))&&
           !strcmp(yyjson_get_str(yyjson_obj_get(src,"id")),"color"))type=HA_FL_BUTTON;
        if(type<0)return -1;
        e->type=(ha_fl_type_t)type;
        if(copy(m->id,sizeof m->id,yyjson_obj_get(src,"id"))||
           copy(m->label,sizeof m->label,yyjson_obj_get(src,"label"))||
           copy(m->text,sizeof m->text,yyjson_obj_get(src,"text"))||
           copy(m->property,sizeof m->property,yyjson_obj_get(src,"propertyKey"))||
           copy(m->align,sizeof m->align,yyjson_obj_get(src,"align")))return -1;
        yyjson_val *options=yyjson_obj_get(src,"options");
        m->selected=-1;
        if(options){
            if(!yyjson_is_arr(options)||yyjson_arr_size(options)>8)return -1;
            m->option_count=(int)yyjson_arr_size(options);
            for(int k=0;k<m->option_count;k++){
                if(copy(m->options[k],sizeof m->options[k],yyjson_arr_get(options,k)))return -1;
                if(!m->options[k][0])return -1;
            }
            m->selected=integer(src,"selected",0,0,m->option_count?m->option_count-1:0);
            if(m->selected<0)return -1;
        }
        m->label_lines=integer(src,"labelLines",1,1,2);
        if(m->label_lines<1)return -1;
        yyjson_val *act=yyjson_obj_get(src,"action");
        if(yyjson_is_obj(act) && (copy(m->action,sizeof m->action,yyjson_obj_get(act,"kind"))||
           copy(m->service,sizeof m->service,yyjson_obj_get(act,"service"))))return -1;
        if(!m->id[0])return -1;
        for(size_t j=0;j<i;j++)if(!strcmp(m->id,dst->meta[j].id))return -1;
        e->id=m->id;
        e->x=(float)number(src,"x",0); e->y=(float)number(src,"y",0);
        e->w=(float)number(src,"w",2);e->h=(float)number(src,"h",2);
        if(!isfinite(e->x)||!isfinite(e->y)||!isfinite(e->w)||!isfinite(e->h)||
           e->x<0||e->y<0||e->w<=0||e->h<=0||
           e->x+e->w>dst->cols+0.01||e->y+e->h>dst->rows+0.01)return -1;
        e->priority=integer(src,"priority",50,-1000,1000);
        e->display_order=integer(src,"order",(int)i,0,10000);
        e->z_index=integer(src,"zIndex",(int)i,-1000,1000);
        e->min_width=integer(src,"minWidth",0,0,1024);
        e->min_height=integer(src,"minHeight",0,0,1024);
        if(e->priority==-1 && number(src,"priority",50)!=-1)return -1;
        if(e->display_order<0||e->min_width<0||e->min_height<0)return -1;
        const char *when=NULL;
        yyjson_val *wv=yyjson_obj_get(src,"visibleWhen");
        if(wv){if(!yyjson_is_str(wv))return -1;when=yyjson_get_str(wv);}
        if(!when||!strcmp(when,"always"))e->visible_when=HA_FL_ALWAYS;
        else if(!strcmp(when,"on")||!strcmp(when,"only_on"))e->visible_when=HA_FL_ONLY_ON;
        else if(!strcmp(when,"off")||!strcmp(when,"only_off"))e->visible_when=HA_FL_ONLY_OFF;
        else return -1;
    }
    /* Explicit opt-in: user-positioned cards retain their saved coordinates.
     * Built-in defaults request bottom docking; custom layouts may disable it. */
    yyjson_val *layout=yyjson_obj_get(v,"layout");
    yyjson_val *dock=yyjson_is_obj(layout)?yyjson_obj_get(layout,"dockControls"):NULL;
    if(dock && !yyjson_is_bool(dock))return -1;
    dst->dock_controls=dock?yyjson_get_bool(dock):0;
    yyjson_val *header=yyjson_is_obj(layout)?yyjson_obj_get(layout,"standardHeader"):NULL;
    if(header && !yyjson_is_bool(header))return -1;
    dst->standard_header=header?yyjson_get_bool(header):0;
    dst->count=count;return 0;
}
int z3_free_card_parse(const char *data,size_t len,const char *domain,
                       z3_free_card_t *out,char *err,size_t cap){
    if(!data||!out||len==0||len>Z3_FREE_JSON_MAX_BYTES){error(err,cap,"invalid JSON length");return -1;}
    yyjson_read_err e={0};yyjson_doc *doc=yyjson_read_opts((char*)data,len,0,NULL,&e);
    if(!doc){error(err,cap,"malformed JSON");return -1;}
    yyjson_val *root=yyjson_doc_get_root(doc),*card=root;
    yyjson_val *cards=yyjson_obj_get(root,"cards");
    if(cards){
        if(!yyjson_is_arr(cards)){yyjson_doc_free(doc);error(err,cap,"cards must be array");return -1;}
        card=NULL;
        size_t len_cards=yyjson_arr_size(cards);
        for(size_t i=0;i<len_cards;i++){
            yyjson_val *next=yyjson_arr_get(cards,i);
            yyjson_val *candidate=yyjson_obj_get(next,"domain");
            if(!domain||!strcmp(domain,yyjson_get_str(candidate)?yyjson_get_str(candidate):"")){
                card=next;break;
            }
        }
    }
    z3_free_card_t tmp={0};
    int rc=card?parse_card(card,&tmp):-1;
    yyjson_doc_free(doc);
    if(rc){error(err,cap,"invalid card layout or domain not found");return -1;}
    /* char * pointers reference our fixed buffers: relocate after copy. */
    *out=tmp;
    for(size_t i=0;i<out->count;i++)out->elements[i].id=out->meta[i].id;
    if(err&&cap)err[0]=0;
    return 0;
}
int z3_free_card_load(const char *path,const char *domain,z3_free_card_t *out,
                       char *err,size_t cap){
    if(!path||!out)return -1;
    struct stat st;
    if(stat(path,&st)||!S_ISREG(st.st_mode)||st.st_size<=0||st.st_size>Z3_FREE_JSON_MAX_BYTES){
        error(err,cap,"invalid file");return -1;
    }
    FILE *f=fopen(path,"rb");if(!f){error(err,cap,"cannot open file");return -1;}
    size_t n=(size_t)st.st_size;char *buf=malloc(n+1);
    if(!buf){fclose(f);return -1;}
    size_t got=fread(buf,1,n,f);fclose(f);buf[got]=0;
    int rc=got==n?z3_free_card_parse(buf,n,domain,out,err,cap):-1;
    if(got!=n)error(err,cap,"short read");
    free(buf);
    return rc;
}
int z3_free_card_calculate(const z3_free_card_t *c,int w,int h,
                            ha_fl_rect_t *rects,size_t capacity){
    if(!c)return -1;
    ha_fl_card_t card={c->cols,c->rows,c->is_on,c->elements,c->count};
    int n=ha_fl_resolve(&card,w,h,rects,capacity);
    if(n>=0 && c->standard_header){
        z3_card_header_layout(c->elements,c->count,rects,w,h);
        n=0;for(size_t i=0;i<c->count;i++)if(rects[i].visible)n++;
    }
    return n;
}

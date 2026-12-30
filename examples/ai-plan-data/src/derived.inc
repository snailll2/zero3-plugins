/* Bounded derived resources; no change to the existing quota or alert ABI. */
#include "history_codec.h"
#include "history_file.h" /* shared reader: legacy v1 JSON and v2 line-appended */
static const char *derived_periods[]={"5h","day","week","month"};
static z3_value *derived_field(z3_resource *r,const char *key){z3_field *f=&r->fields[r->field_count++];snprintf(f->key,sizeof f->key,"%s",key);return &f->value;}
static void derived_init(z3_resource *r,const char *id,const char *type,const char *name){memset(r,0,sizeof *r);snprintf(r->id,sizeof r->id,"%s",id);snprintf(r->type,sizeof r->type,"%s",type);snprintf(r->name,sizeof r->name,"%s",name);r->quality=Z3_UNAVAILABLE;}
static void overview_build(const worker *w,z3_resource *r){
 derived_init(r,PLAN_ID ".dashboard.overview","ai_plan_overview","AI Plan Overview");r->quality=Z3_VALID;
 for(int i=0;i<w->cfg.count;i++){char k[24];snprintf(k,sizeof k,"name_%d",i);z3_value *n=derived_field(r,k);n->kind=Z3_V_STRING;snprintf(n->as.text,sizeof n->as.text,"%s",w->cfg.sources[i].name);snprintf(k,sizeof k,"quota_%d",i);z3_value *v=derived_field(r,k);v->kind=Z3_V_STRING;int p[4]={-1,-1,-1,-1};const z3_resource *q=&w->last[i];if(q->quality==Z3_VALID||q->quality==Z3_STALE)for(int j=0;j<4;j++){char field[24];snprintf(field,sizeof field,"used_%s",derived_periods[j]);const z3_value *x=z3_resource_field(q,field);if(x&&x->kind==Z3_V_REAL&&x->as.real>=0&&x->as.real<=100)p[j]=(int)(x->as.real+0.5);}
 snprintf(v->as.text,sizeof v->as.text,"%d,%d,%d,%d,%d",q->quality,p[0],p[1],p[2],p[3]);}
}
/* A second Resource preserves the original overview wire contract. */
static void overview_select_build(const worker *w,z3_resource *r){overview_build(w,r);snprintf(r->id,sizeof r->id,PLAN_ID ".dashboard.overview.selectable");snprintf(r->name,sizeof r->name,"AI Plan Overview (selectable)");for(int i=0;i<w->cfg.count;i++)snprintf(r->fields[2*i].value.as.text,Z3_TEXT_CAP,"%s|%s",w->cfg.sources[i].id,w->cfg.sources[i].name);}
static void history_init(z3_resource *r,const plan_source *s){char id[Z3_RESOURCE_ID_CAP];snprintf(id,sizeof id,PLAN_ID ".%s.history",s->id);derived_init(r,id,"ai_plan_history",s->name);for(int k=0;k<4;k++){z3_value *v=derived_field(r,derived_periods[k]);v->kind=Z3_V_STRING;}for(int k=0;k<4;k++){char key[24];snprintf(key,sizeof key,"last_%s",derived_periods[k]);z3_value *v=derived_field(r,key);v->kind=Z3_V_INT;}z3_value *v=derived_field(r,"stale_seconds");v->kind=Z3_V_INT;v=derived_field(r,"stale_mask");v->kind=Z3_V_INT;for(int k=0;k<4;k++){char key[24];snprintf(key,sizeof key,"ranges_%s",derived_periods[k]);v=derived_field(r,key);v->kind=Z3_V_STRING;}v=derived_field(r,"range_at");v->kind=Z3_V_INT;}
static void history_quality(z3_resource *r,int64_t now,unsigned stale){int64_t last=0,mask=0;for(int k=0;k<4;k++){int64_t t=r->fields[k+4].value.as.i;if(t>last)last=t;if(t&&now-t>(int64_t)stale)mask|=1<<k;}r->fields[8].value.as.i=stale;r->fields[9].value.as.i=mask;r->quality=!last?Z3_UNAVAILABLE:now-last>(int64_t)stale?Z3_STALE:Z3_VALID;}
/* Last 12 observations, timestamps and discontinuity flags. Missing windows and
 * reset changes break a line, never synthesize zero. 12 x 17 bytes fits 256. */
static int history_parse(z3_resource *r,const plan_source *s,const char *buf,size_t n,int64_t now,unsigned stale){
 /* Same parse entry as the collector: accepts the legacy v1 document and the
  * v2 line-appended store; the v1-shaped synthesized doc keeps the checks
  * below (version/source_id/samples) unchanged. */
 history_init(r,s);yyjson_doc *d=z3_history_doc_any(buf,n,s->id);if(!d)return Z3_INVALID;
 yyjson_val *o=yyjson_doc_get_root(d),*a=yyjson_obj_get(o,"samples");const char *id=yyjson_get_str(yyjson_obj_get(o,"source_id"));int rc=Z3_INVALID;
 if(!id||strcmp(id,s->id)||!yyjson_is_uint(yyjson_obj_get(o,"version"))||yyjson_get_uint(yyjson_obj_get(o,"version"))!=1||!yyjson_is_arr(a)||yyjson_arr_size(a)>1000)goto done;
 size_t count=yyjson_arr_size(a),start=count>12?count-12:0;int64_t last=0,reset[4]={0};bool connected[4]={0};
 typedef struct {int64_t t;int pct,segment;} sample_point;
 sample_point *samples=calloc(count?count*4:1,sizeof *samples);if(!samples)goto done;
 int lengths[4]={0},segments[4]={0};
 for(size_t i=0;i<count;i++){yyjson_val *sample=yyjson_arr_get(a,i),*ts=yyjson_obj_get(sample,"observed_at"),*windows=yyjson_obj_get(sample,"windows");const char *vendor=yyjson_get_str(yyjson_obj_get(sample,"vendor"));if(!yyjson_is_uint(ts)||yyjson_get_uint(ts)>(uint64_t)(now+60)||yyjson_get_uint(ts)<=(uint64_t)last||!vendor||!yyjson_is_obj(windows))goto free_samples;last=(int64_t)yyjson_get_uint(ts);
 if(strcmp(vendor,s->vendor)){for(int k=0;k<4;k++){r->fields[k].value.as.text[0]=0;r->fields[k+4].value.as.i=0;connected[k]=false;lengths[k]=0;segments[k]++;}continue;}
 for(int k=0;k<4;k++){yyjson_val *win=yyjson_obj_get(windows,derived_periods[k]),*pct=yyjson_obj_get(win,"used_percent"),*rst=yyjson_obj_get(win,"reset_at");double p=yyjson_get_num(pct);if(!yyjson_is_num(pct)||!(p>=0&&p<=100)){connected[k]=false;continue;}int64_t next=yyjson_is_uint(rst)&&yyjson_get_uint(rst)<=INT64_MAX?(int64_t)yyjson_get_uint(rst):0;int join=connected[k]&&next>0&&next==reset[k];if(!join)segments[k]++;
 samples[k*count+lengths[k]++]=(sample_point){last,(int)(p+0.5),segments[k]};
 connected[k]=true;reset[k]=next;r->fields[k+4].value.as.i=last;if(i<start)continue;
 char *text=r->fields[k].value.as.text;size_t used=strlen(text);int z=snprintf(text+used,Z3_TEXT_CAP-used,"%lld,%d,%d;",(long long)last,(int)(p+0.5),used?join:0);if(z<0||(size_t)z>=Z3_TEXT_CAP-used)goto free_samples;connected[k]=true;reset[k]=next;r->fields[k+4].value.as.i=last;}}
 for(int k=0;k<4;k++){
  sample_point *series=samples+k*count;char *out=r->fields[10+k].value.as.text;size_t off=0;
  for(int range=0;range<RANGE_COUNT;range++){
   int first=0;while(first<lengths[k]&&series[first].t<now-history_spans[range])first++;
   int end=lengths[k];while(end>first&&series[end-1].t>now)end--;int available=end-first,take=available<RANGE_POINTS?available:RANGE_POINTS;history_point selected[RANGE_POINTS];int prior=-1;
   for(int j=0;j<take;j++){int ix=first+(take==1?0:j*(available-1)/(take-1));selected[j]=(history_point){series[ix].t,series[ix].pct,prior>=0&&series[prior].segment==series[ix].segment};prior=ix;}
   if(range)out[off++]='|';
   int len=history_pack(out+off,Z3_TEXT_CAP-off,selected,take);if(len<0)goto free_samples;off+=(size_t)len;
  }
 }
 r->fields[14].value.as.i=now;history_quality(r,now,stale);rc=z3_resource_validate(r);
 free_samples:free(samples);
 done:yyjson_doc_free(d);if(rc)history_init(r,s);return rc;
}
static int private_open_at(int parent,const char *name,int dir){int fd=openat(parent,name,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|(dir?O_DIRECTORY:0));if(fd<0)return -1;struct stat st;if(fstat(fd,&st)||st.st_uid!=getuid()||(st.st_mode&077)||(dir?!S_ISDIR(st.st_mode):(!S_ISREG(st.st_mode)||st.st_nlink!=1))){close(fd);return -1;}return fd;}
static bool same_history_stat(const struct stat *a,const struct stat *b){return a->st_dev==b->st_dev&&a->st_ino==b->st_ino&&a->st_size==b->st_size&&a->st_mtim.tv_sec==b->st_mtim.tv_sec&&a->st_mtim.tv_nsec==b->st_mtim.tv_nsec&&a->st_ctim.tv_sec==b->st_ctim.tv_sec&&a->st_ctim.tv_nsec==b->st_ctim.tv_nsec;}
static void history_load(worker *w,int i,z3_resource *r,int64_t now){const plan_source *s=&w->cfg.sources[i];history_init(r,s);bool cached=w->history_cached[i];w->history_cached[i]=false;int root=open(w->cfg.dir,O_RDONLY|O_DIRECTORY|O_NOFOLLOW);if(root<0)return;int state=private_open_at(root,".collector-state",1);close(root);if(state<0)return;int dir=private_open_at(state,"history",1);close(state);if(dir<0)return;char name[64];snprintf(name,sizeof name,"%s.json",s->id);int fd=private_open_at(dir,name,0);close(dir);if(fd<0)return;struct stat st;if(fstat(fd,&st)||st.st_size<=0||st.st_size>512*1024){close(fd);return;}if(cached&&same_history_stat(&st,&w->history_stat[i])&&now/300==w->histories[i].fields[14].value.as.i/300){close(fd);*r=w->histories[i];history_quality(r,now,w->cfg.stale);w->history_cached[i]=true;return;}size_t size=(size_t)st.st_size;char *buf=malloc(size);if(!buf){close(fd);return;}size_t n=0;while(n<size){ssize_t got=read(fd,buf+n,size-n);if(got<0&&errno==EINTR)continue;if(got<=0)break;n+=(size_t)got;}struct stat after;int unchanged=!fstat(fd,&after)&&same_history_stat(&st,&after);close(fd);if(n==size&&unchanged&&!history_parse(r,s,buf,n,now,w->cfg.stale)){w->history_stat[i]=st;w->history_cached[i]=true;}free(buf);}
static void derived_publish(worker *w,int i,int64_t now){z3_resource r;history_load(w,i,&r,now);if(memcmp(&r,&w->histories[i],sizeof r)){if(!w->host.publish(w->host.context,w->host.identity,&r))w->histories[i]=r;else w->history_cached[i]=false;}overview_build(w,&r);if(memcmp(&r,&w->overview,sizeof r)&&!w->host.publish(w->host.context,w->host.identity,&r))w->overview=r;overview_select_build(w,&r);if(memcmp(&r,&w->overview_select,sizeof r)&&!w->host.publish(w->host.context,w->host.identity,&r))w->overview_select=r;}

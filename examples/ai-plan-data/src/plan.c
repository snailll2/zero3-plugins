#include "plan.h"
#include <yyjson.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
static const char *periods[]={"5h","day","week","month"};
static const char *str(yyjson_val *v){const char *s=yyjson_get_str(v);return s&&strlen(s)==yyjson_get_len(v)?s:NULL;}
static int token(const char *s,size_t n){return s&&*s&&strlen(s)<n&&strspn(s,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==strlen(s);}
static int unique(yyjson_val *o){if(!yyjson_is_obj(o))return 0;size_t i,m;yyjson_val *k,*v;yyjson_obj_foreach(o,i,m,k,v){const char *s=str(k);if(!s)return 0;size_t j,l;yyjson_val *k2,*v2;yyjson_obj_foreach(o,j,l,k2,v2){if(j>=i)break;if(!strcmp(s,yyjson_get_str(k2)))return 0;}}return 1;}
static int parse_uint(const char *s,unsigned max,unsigned *out){unsigned v=0;if(!s||!*s)return 0;for(;*s;s++){if(*s<'0'||*s>'9'||v>max/10)return 0;v=v*10+(unsigned)(*s-'0');if(v>max)return 0;}if(!v)return 0;*out=v;return 1;}
int plan_config_parse(plan_config *out,const char *json,size_t n){
 if(!out||!json||n>4096)return Z3_INVALID;
 yyjson_doc *d=yyjson_read(json,n,0);if(!d)return Z3_INVALID;yyjson_val *o=yyjson_doc_get_root(d),*arr=yyjson_obj_get(o,"sources"),*interval=yyjson_obj_get(o,"interval"),*stale=yyjson_obj_get(o,"stale_seconds");
 const char *dir=str(yyjson_obj_get(o,"snapshot_dir"));plan_config c={0};int rc=Z3_INVALID;
 if(!unique(o)||!yyjson_is_true(yyjson_obj_get(o,"enabled"))||!dir||dir[0]!='/'||strlen(dir)>=sizeof c.dir||!yyjson_is_uint(interval)||!yyjson_is_uint(stale)||yyjson_get_uint(interval)<5||yyjson_get_uint(interval)>300||yyjson_get_uint(stale)<60||yyjson_get_uint(stale)>86400||!yyjson_is_arr(arr)||yyjson_arr_size(arr)<1||yyjson_arr_size(arr)>PLAN_MAX)goto done;
 c.warning=80;c.critical=95;c.forecast_minutes=60;
 const char *keys[]={"alert_warning","alert_critical","alert_forecast_minutes"};unsigned *targets[]={&c.warning,&c.critical,&c.forecast_minutes};
 for(int k=0;k<3;k++){yyjson_val *x=yyjson_obj_get(o,keys[k]);if(x){if(!yyjson_is_uint(x)||yyjson_get_uint(x)<1||yyjson_get_uint(x)>(k==2?1440u:100u))goto done;*targets[k]=(unsigned)yyjson_get_uint(x);}}
 yyjson_val *en=yyjson_obj_get(o,"alerts_enabled");if(en&&!yyjson_is_bool(en))goto done;c.alerts_enabled=yyjson_is_true(en);if(c.warning>=c.critical)goto done;
 c.interval=yyjson_get_uint(interval);c.stale=yyjson_get_uint(stale);strcpy(c.dir,dir);
 size_t i,m;yyjson_val *v;yyjson_arr_foreach(arr,i,m,v){const char *s=str(v);char b[160];if(!s||strlen(s)>=sizeof b)goto done;strcpy(b,s);char *p=strchr(b,'|');if(!p)goto done;*p++=0;char *q=strchr(p,'|');if(!q)goto done;*q++=0;if(!token(b,sizeof c.sources[i].id)||!token(p,sizeof c.sources[i].vendor)||!*q||strchr(q,'|')||strlen(q)>=sizeof c.sources[i].name)goto done;for(size_t j=0;j<i;j++)if(!strcmp(b,c.sources[j].id))goto done;strcpy(c.sources[i].id,b);strcpy(c.sources[i].vendor,p);strcpy(c.sources[i].name,q);c.count++;}
 for(int k=0;k<c.count;k++)c.policies[k]=(plan_alarm_policy){c.alerts_enabled,c.warning,c.critical,c.forecast_minutes};
 yyjson_val *pol=yyjson_obj_get(o,"alert_policies");unsigned seen=0;
 if(pol){if(!yyjson_is_arr(pol)||yyjson_arr_size(pol)>PLAN_MAX)goto done;
  yyjson_arr_foreach(pol,i,m,v){const char *s=str(v);char b[128];if(!s||strlen(s)>=sizeof b)goto done;strcpy(b,s);char *vendor=strchr(b,'|');if(!vendor)goto done;*vendor++=0;char *mode=strchr(vendor,'|');if(!mode)goto done;*mode++=0;
   int k;for(k=0;k<c.count;k++)if(!strcmp(b,c.sources[k].id)&&!strcmp(vendor,c.sources[k].vendor))break;
   if(k==c.count||(seen&(1u<<k)))goto done;
   seen|=1u<<k;
   if(!strcmp(mode,"off")){c.policies[k].enabled=false;continue;}
   char *crit=strchr(mode,'|');if(!crit)goto done;*crit++=0;char *lead=strchr(crit,'|');if(!lead)goto done;*lead++=0;
   plan_alarm_policy *p=&c.policies[k];if(!parse_uint(mode,99,&p->warning)||!parse_uint(crit,100,&p->critical)||p->warning>=p->critical||!parse_uint(lead,1440,&p->forecast_minutes))goto done;
  }
 }
 *out=c;rc=Z3_OK;
 done:yyjson_doc_free(d);return rc;
}
static z3_value *field(z3_resource *r,const char *key){z3_field *f=&r->fields[r->field_count++];strcpy(f->key,key);return &f->value;}
void plan_resource_init(z3_resource *r,const plan_source *s){
 memset(r,0,sizeof *r);snprintf(r->id,sizeof r->id,PLAN_ID ".%s",s->id);strcpy(r->type,PLAN_TYPE);strcpy(r->name,s->name);r->quality=Z3_UNAVAILABLE;
 z3_value *v=field(r,"vendor");v->kind=Z3_V_STRING;strcpy(v->as.text,s->vendor);field(r,"observed_at");
 for(int i=0;i<4;i++){char k[32];snprintf(k,sizeof k,"used_%s",periods[i]);field(r,k);snprintf(k,sizeof k,"reset_%s",periods[i]);field(r,k);}
 field(r,"api_tokens_1d");field(r,"api_tokens_7d");field(r,"api_tokens_30d");field(r,"api_requests_30d");field(r,"api_cost_usd_30d");field(r,"api_data_refreshed_at");
}
int plan_snapshot_parse(z3_resource *r,const plan_source *s,const char *json,size_t n,int64_t now,unsigned stale){
 plan_resource_init(r,s);if(!json||!n||n>PLAN_FILE_MAX)return Z3_INVALID;yyjson_doc *d=yyjson_read(json,n,0);if(!d)return Z3_INVALID;yyjson_val *o=yyjson_doc_get_root(d),*windows=yyjson_obj_get(o,"windows"),*ts=yyjson_obj_get(o,"observed_at");const char *vendor=str(yyjson_obj_get(o,"vendor")),*id=str(yyjson_obj_get(o,"source_id"));int rc=Z3_INVALID;
 if(!unique(o)||!unique(windows)||!vendor||strcmp(vendor,s->vendor)||!id||strcmp(id,s->id)||!yyjson_is_uint(yyjson_obj_get(o,"version"))||yyjson_get_uint(yyjson_obj_get(o,"version"))!=1||!yyjson_is_uint(ts)||yyjson_get_uint(ts)>INT64_MAX)goto done;
 int64_t observed=(int64_t)yyjson_get_uint(ts);if(observed<=0||now<=0||observed>now+60)goto done; r->fields[1].value.kind=Z3_V_INT;r->fields[1].value.as.i=observed;
 int count=0;for(int i=0;i<4;i++){yyjson_val *w=yyjson_obj_get(windows,periods[i]);if(!w||yyjson_is_null(w))continue;if(!unique(w))goto done;yyjson_val *p=yyjson_obj_get(w,"used_percent"),*reset=yyjson_obj_get(w,"reset_at");if(!yyjson_is_num(p))goto done;double x=yyjson_get_num(p);if(!isfinite(x)||x<0||x>100)goto done;z3_value *a=&r->fields[2+2*i].value,*b=&r->fields[3+2*i].value;a->kind=Z3_V_REAL;a->as.real=x;count++;if(reset&&!yyjson_is_null(reset)){if(!yyjson_is_uint(reset)||yyjson_get_uint(reset)>INT64_MAX)goto done;b->kind=Z3_V_INT;b->as.i=(int64_t)yyjson_get_uint(reset);if(b->as.i<=now){a->kind=Z3_V_NULL;b->kind=Z3_V_NULL;count--;}}}
 yyjson_val *api=yyjson_obj_get(o,"api_usage");int api_count=0;
 if(api&&!yyjson_is_null(api)){
  if(!unique(api))goto done;
  const char *names[]={"tokens_1d","tokens_7d","tokens_30d","requests_30d"};
  for(int i=0;i<4;i++){yyjson_val *x=yyjson_obj_get(api,names[i]);if(!x||!yyjson_is_uint(x)||yyjson_get_uint(x)>INT64_MAX)goto done;r->fields[10+i].value.kind=Z3_V_INT;r->fields[10+i].value.as.i=(int64_t)yyjson_get_uint(x);api_count++;}
  yyjson_val *cost=yyjson_obj_get(api,"cost_usd_30d");if(cost&&!yyjson_is_null(cost)){if(!yyjson_is_num(cost)||!isfinite(yyjson_get_num(cost))||yyjson_get_num(cost)<0)goto done;r->fields[14].value.kind=Z3_V_REAL;r->fields[14].value.as.real=yyjson_get_num(cost);api_count++;}
  yyjson_val *fresh=yyjson_obj_get(api,"data_refreshed_at");if(!fresh||!yyjson_is_uint(fresh)||yyjson_get_uint(fresh)>INT64_MAX||(int64_t)yyjson_get_uint(fresh)!=observed)goto done;r->fields[15].value.kind=Z3_V_INT;r->fields[15].value.as.i=observed;api_count++;
 }
 /* Analytics refresh is normally multi-hour, not quota polling cadence. */
 if(api_count&&!strcmp(s->vendor,"claude_console")&&stale<21600)stale=21600;
 r->quality=(!count&&!api_count)?Z3_UNAVAILABLE:(now-observed>(int64_t)stale?Z3_STALE:Z3_VALID);rc=z3_resource_validate(r);
 done:yyjson_doc_free(d);if(rc)plan_resource_init(r,s);return rc;
}

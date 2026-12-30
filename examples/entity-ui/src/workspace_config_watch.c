#include "workspace_config_watch.h"
#include <stdlib.h>
#include <string.h>
static bool valid(const z3_ws_config_ops *o){return o&&o->supports&&o->watch&&o->unwatch&&o->snapshot;}
static bool package_ok(const char *s){return s&&s[0]>='a'&&s[0]<='z'&&strlen(s)<32&&strspn(s,"abcdefghijklmnopqrstuvwxyz0123456789_-")==strlen(s);}
static z3_ws_config_entry *find(z3_ws_config_entry *a,size_t n,const char *id){for(size_t i=0;i<n;i++)if(!strcmp(a[i].package,id))return &a[i];return NULL;}
static int copy(const char *json,size_t n,char **out,size_t *len){
 *out=NULL;*len=0;if(!json)return n?Z3_INVALID:Z3_OK;
 if(!n||n>Z3_WS_CONFIG_JSON_MAX||memchr(json,0,n))return Z3_INVALID;
 *out=malloc(n+1);if(!*out)return Z3_FAILED;memcpy(*out,json,n);(*out)[n]=0;*len=n;return Z3_OK;
}
static int release(z3_ws_config_entry *a,size_t *n,const z3_ws_config_ops *o){
 int rc=Z3_OK;for(size_t i=0;i<*n;i++){int r=o->unwatch(o->ctx,a[i].package);if(r)rc=r;free(a[i].json);memset(&a[i],0,sizeof a[i]);}*n=0;return rc;
}
static int read_value(const z3_ws_config_ops *o,const char *id,char **out,size_t *len){
 *out=NULL;*len=0;int rc=o->snapshot(o->ctx,id,out,len);
 if(!rc&&((!*out&&*len)||(*out&&(!*len||*len>Z3_WS_CONFIG_JSON_MAX||memchr(*out,0,*len)))))rc=Z3_INVALID;
 if(rc){free(*out);*out=NULL;*len=0;}return rc;
}
int z3_ws_config_begin(z3_ws_config_watch *s){if(!s||s->staging)return Z3_INVALID;if(s->fault)return s->fault;s->staging=true;return Z3_OK;}
int z3_ws_config_get(z3_ws_config_watch *s,const z3_ws_config_ops *o,const char *id,char **out,size_t *len){
 if(!out||!len)return Z3_INVALID;
 *out=NULL;*len=0;
 if(!s||!valid(o)||!package_ok(id)||!s->staging)return Z3_INVALID;
 z3_ws_config_entry *e=find(s->stage,s->stage_count,id);if(e)return copy(e->json,e->len,out,len);
 z3_ws_config_entry *old=find(s->active,s->active_count,id);
 if(!old){int rc=o->supports(o->ctx,id);if(rc==Z3_NOT_FOUND)return Z3_OK;if(rc)return rc;}
 if(s->stage_count>=Z3_WS_CONFIG_MAX)return Z3_LIMIT;
 int rc=o->watch(o->ctx,id);if(rc)return rc;
 e=&s->stage[s->stage_count++];strcpy(e->package,id);
 rc=read_value(o,id,&e->json,&e->len);
 if(rc==Z3_NOT_FOUND||rc==Z3_OFFLINE){rc=old?copy(old->json,old->len,&e->json,&e->len):Z3_OK;}
 if(rc)return rc;
 return copy(e->json,e->len,out,len);
}
int z3_ws_config_finish(z3_ws_config_watch *s,const z3_ws_config_ops *o,bool commit){
 if(!s||!valid(o)||!s->staging)return Z3_INVALID;
 int rc;
 if(commit){rc=release(s->active,&s->active_count,o);memcpy(s->active,s->stage,sizeof s->active);s->active_count=s->stage_count;memset(s->stage,0,sizeof s->stage);s->stage_count=0;s->dirty=false;}
 else{rc=release(s->stage,&s->stage_count,o);/* Do not retry a rejected snapshot forever. A later change can retry. */s->dirty=false;}
 s->staging=false;if(rc)s->fault=rc;return rc;
}
int z3_ws_config_poll(z3_ws_config_watch *s,const z3_ws_config_ops *o,bool *changed){
 if(!changed)return Z3_INVALID;
 *changed=false;if(!s||!valid(o)||s->staging)return Z3_INVALID;if(s->fault)return s->fault;
 int result=Z3_OK;
 for(size_t i=0;i<s->active_count;i++){
  z3_ws_config_entry *e=&s->active[i];char *json=NULL;size_t n=0;int rc=read_value(o,e->package,&json,&n);
  if(rc==Z3_NOT_FOUND||rc==Z3_OFFLINE)continue;
  if(rc){result=rc;continue;}
  if(n!=e->len||(n&&memcmp(json,e->json,n))){free(e->json);e->json=json;e->len=n;s->dirty=true;}else free(json);
 }
 *changed=s->dirty;return result;
}
int z3_ws_config_clear(z3_ws_config_watch *s,const z3_ws_config_ops *o){
 if(!s||!valid(o))return Z3_INVALID;
 int rc=release(s->stage,&s->stage_count,o),other=release(s->active,&s->active_count,o);
 s->staging=s->dirty=false;if(rc||other)s->fault=rc?rc:other;return s->fault;
}

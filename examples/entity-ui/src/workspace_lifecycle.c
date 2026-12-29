#include "workspace_lifecycle.h"
#include <string.h>
static bool valid(const char *id){
 if(!id||id[0]<'a'||id[0]>'z')return false;
 size_t n=0;while(n<32&&id[n])++n;
 return n<32&&strspn(id,"abcdefghijklmnopqrstuvwxyz0123456789_-")==n;
}
static bool ops_ok(const z3_ws_lifecycle_ops *o){return o&&o->prepare&&o->release&&o->restore;}
bool z3_ws_lifecycle_frozen(const z3_ws_lifecycle *s){return !s||s->state!=Z3_WS_RUNNING;}
int z3_ws_lifecycle_quiesce(z3_ws_lifecycle *s,const z3_ws_lifecycle_ops *o,const char *id){
 if(!s||!ops_ok(o)||!valid(id))return Z3_INVALID;
 if(s->state==Z3_WS_QUIESCED&&!strcmp(s->package,id))return Z3_OK;
 if(s->state!=Z3_WS_RUNNING)return Z3_CONFLICT;
 /* Pure preflight: a refusal leaves the previous UI untouched. */
 int rc=o->prepare(o->context,id);if(rc)return rc;
 memcpy(s->package,id,strlen(id)+1);s->state=Z3_WS_RELEASING;
 rc=o->release(o->context);s->state=rc?Z3_WS_FAULTED:Z3_WS_QUIESCED;
 return rc;
}
int z3_ws_lifecycle_activate(z3_ws_lifecycle *s,const z3_ws_lifecycle_ops *o,const char *id){
 if(!s||!ops_ok(o)||!valid(id))return Z3_INVALID;
 if(s->state!=Z3_WS_QUIESCED||strcmp(s->package,id))return Z3_CONFLICT;
 s->state=Z3_WS_RESTORING;int rc=o->restore(o->context);
 if(rc){s->state=Z3_WS_FAULTED;return rc;}
 memset(s->package,0,sizeof s->package);s->state=Z3_WS_RUNNING;return Z3_OK;
}

int z3_ws_release_watches(char ids[][Z3_RESOURCE_ID_CAP],size_t *count,void *ctx,int (*unwatch)(void *,const char *)){
 if(!ids||!count||!unwatch)return Z3_INVALID;
 size_t keep=0,n=*count;int rc=Z3_OK;
 for(size_t i=0;i<n;i++)if(ids[i][0]){
  int r=unwatch(ctx,ids[i]);
  if(r){if(!rc)rc=r;if(keep!=i)memcpy(ids[keep],ids[i],sizeof ids[0]);keep++;}
 }
 for(size_t i=keep;i<n;i++)memset(ids[i],0,sizeof ids[0]);
 *count=keep;return rc;
}

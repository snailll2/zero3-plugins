#include "workspace_lifecycle.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct {z3_ws_lifecycle *state;int pre,rel,res;unsigned p,q,a;} fixture;
static int prepare(void *ctx,const char *id){fixture*f=ctx;assert(!strcmp(id,"test-package"));assert(!z3_ws_lifecycle_frozen(f->state));++f->p;return f->pre;}
static int release(void *ctx){fixture*f=ctx;assert(f->state->state==Z3_WS_RELEASING);assert(z3_ws_lifecycle_frozen(f->state));++f->q;return f->rel;}
static int restore(void *ctx){fixture*f=ctx;assert(f->state->state==Z3_WS_RESTORING);assert(z3_ws_lifecycle_frozen(f->state));++f->a;return f->res;}
typedef struct {unsigned calls,fail_calls;bool fail;} watch_fixture;
static int release_watch(void *ctx,const char *id){watch_fixture *f=ctx;f->calls++;if(!strcmp(id,"sensor.fail")){f->fail_calls++;if(f->fail)return Z3_FAILED;}return Z3_OK;}
static void watch_test(void){
 char ids[5][Z3_RESOURCE_ID_CAP]={"sensor.ok","sensor.fail","sensor.ok","","sensor.fail"};size_t n=5;
 watch_fixture f={.fail=true};assert(z3_ws_release_watches(ids,&n,&f,release_watch)==Z3_FAILED);
 assert(n==2&&f.calls==4&&f.fail_calls==2&&!strcmp(ids[0],"sensor.fail")&&!strcmp(ids[1],"sensor.fail")&&!ids[2][0]);
 f.fail=false;assert(!z3_ws_release_watches(ids,&n,&f,release_watch));assert(!n&&f.calls==6&&f.fail_calls==4&&!ids[0][0]);
 assert(!z3_ws_release_watches(ids,&n,&f,release_watch)&&f.calls==6);
}
int main(void){watch_test();
 z3_ws_lifecycle s={0};fixture f={.state=&s};z3_ws_lifecycle_ops o={&f,prepare,release,restore};
 assert(z3_ws_lifecycle_activate(&s,&o,"test-package")==Z3_CONFLICT);
 assert(z3_ws_lifecycle_quiesce(&s,&o,"../test")==Z3_INVALID);
 f.pre=Z3_UNSUPPORTED;assert(z3_ws_lifecycle_quiesce(&s,&o,"test-package")==Z3_UNSUPPORTED);assert(!z3_ws_lifecycle_frozen(&s)&&!f.q);
 f.pre=0;assert(z3_ws_lifecycle_quiesce(&s,&o,"test-package")==Z3_OK);assert(s.state==Z3_WS_QUIESCED&&f.q==1);
 assert(z3_ws_lifecycle_quiesce(&s,&o,"test-package")==Z3_OK&&f.q==1);
 assert(z3_ws_lifecycle_quiesce(&s,&o,"other")==Z3_CONFLICT);
 assert(z3_ws_lifecycle_activate(&s,&o,"other")==Z3_CONFLICT&&!f.a);
 assert(z3_ws_lifecycle_activate(&s,&o,"test-package")==Z3_OK);assert(!z3_ws_lifecycle_frozen(&s)&&!s.package[0]&&f.a==1);
 f.rel=Z3_FAILED;assert(z3_ws_lifecycle_quiesce(&s,&o,"test-package")==Z3_FAILED);assert(s.state==Z3_WS_FAULTED);
 assert(z3_ws_lifecycle_quiesce(&s,&o,"test-package")==Z3_CONFLICT);assert(z3_ws_lifecycle_activate(&s,&o,"test-package")==Z3_CONFLICT);
 memset(&s,0,sizeof s);f.rel=0;f.res=Z3_NOT_FOUND;
 assert(z3_ws_lifecycle_quiesce(&s,&o,"test-package")==Z3_OK);
 assert(z3_ws_lifecycle_activate(&s,&o,"test-package")==Z3_NOT_FOUND);assert(s.state==Z3_WS_FAULTED);
 assert(z3_ws_lifecycle_activate(&s,&o,"test-package")==Z3_CONFLICT);
 puts("PASS workspace lifecycle owner gate: prepare/refusal, freeze, identity, idempotent quiesce, sticky release/restore failures");return 0;
}

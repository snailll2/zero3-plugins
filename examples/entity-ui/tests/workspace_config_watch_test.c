#include "workspace_config_watch.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {int refs[16],status,release_error;const char *json;} fixture;
static unsigned idx(const char *id){assert(id[0]=='p');unsigned i=(unsigned)atoi(id+1);assert(i<16);return i;}
static int supports(void *v,const char *id){(void)v;return !strcmp(id,"none")?Z3_NOT_FOUND:Z3_OK;}
static int watch(void *v,const char *id){fixture *f=v;f->refs[idx(id)]++;return Z3_OK;}
static int unwatch(void *v,const char *id){fixture *f=v;assert(f->refs[idx(id)]>0);f->refs[idx(id)]--;return f->release_error;}
static int snap(void *v,const char *id,char **j,size_t *n){fixture *f=v;(void)id;*j=NULL;*n=0;if(f->status)return f->status;if(f->json){*n=strlen(f->json);*j=malloc(*n+1);assert(*j);memcpy(*j,f->json,*n+1);}return Z3_OK;}
static void get(z3_ws_config_watch *s,z3_ws_config_ops *o,const char *id,const char *expected){char *j=NULL;size_t n=0;assert(!z3_ws_config_get(s,o,id,&j,&n));assert(expected?j&&n==strlen(expected)&&!strcmp(j,expected):!j&&!n);free(j);}
int main(void){
 fixture f={.status=Z3_NOT_FOUND};z3_ws_config_ops o={&f,supports,watch,unwatch,snap};z3_ws_config_watch s={0};bool changed=false;
 assert(!z3_ws_config_begin(&s));get(&s,&o,"none",NULL);get(&s,&o,"p0",NULL);get(&s,&o,"p0",NULL);assert(f.refs[0]==1);assert(!z3_ws_config_finish(&s,&o,true));
 assert(!z3_ws_config_poll(&s,&o,&changed)&&!changed);
 f.status=Z3_OK;f.json="{\"a\":1}";assert(!z3_ws_config_poll(&s,&o,&changed)&&changed);
 assert(!z3_ws_config_begin(&s));get(&s,&o,"p0",f.json);f.json="{\"a\":2}";get(&s,&o,"p0","{\"a\":1}");assert(f.refs[0]==2);assert(!z3_ws_config_finish(&s,&o,true)&&f.refs[0]==1);
 assert(!z3_ws_config_poll(&s,&o,&changed)&&changed);assert(!z3_ws_config_begin(&s));get(&s,&o,"p0",f.json);assert(!z3_ws_config_finish(&s,&o,true));assert(!z3_ws_config_poll(&s,&o,&changed)&&!changed);
 f.status=Z3_OFFLINE;assert(!z3_ws_config_poll(&s,&o,&changed)&&!changed);assert(!z3_ws_config_begin(&s));get(&s,&o,"p0",f.json);get(&s,&o,"p1",NULL);assert(!z3_ws_config_finish(&s,&o,false)&&f.refs[0]==1&&!f.refs[1]);
 f.status=Z3_OK;f.json=NULL;assert(!z3_ws_config_poll(&s,&o,&changed)&&changed);assert(!z3_ws_config_begin(&s));get(&s,&o,"p0",NULL);assert(!z3_ws_config_finish(&s,&o,true));assert(!z3_ws_config_poll(&s,&o,&changed)&&!changed);
 assert(!z3_ws_config_begin(&s));for(unsigned i=0;i<8;i++){char id[8];snprintf(id,sizeof id,"p%u",i);get(&s,&o,id,NULL);}char *j;size_t n;assert(z3_ws_config_get(&s,&o,"p8",&j,&n)==Z3_LIMIT&&!j);assert(!z3_ws_config_finish(&s,&o,false));assert(f.refs[0]==1);for(int i=1;i<16;i++)assert(!f.refs[i]);
 f.status=Z3_INVALID;assert(z3_ws_config_poll(&s,&o,&changed)==Z3_INVALID);f.status=Z3_OK;assert(!z3_ws_config_poll(&s,&o,&changed)&&!changed);
 f.release_error=Z3_FAILED;assert(z3_ws_config_clear(&s,&o)==Z3_FAILED&&!f.refs[0]);assert(z3_ws_config_begin(&s)==Z3_FAILED);
 puts("PASS async arrival, shared package snapshot, independent stage ownership, disconnect/default, cap, abort, cleanup fault");return 0;
}

#ifndef Z3_FREE_CARD_OVERRIDES_H
#define Z3_FREE_CARD_OVERRIDES_H
#include "z3_free_card.h"
#include "yyjson.h"
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#define Z3_FREE_OVERRIDES "free_card_overrides"
#define Z3_FREE_OVERRIDE_LIMIT 32u
#define Z3_FREE_OVERRIDE_BYTES 16384u
/* A single Core-owned layout snapshot contains both geometry and overrides.
 * The signed domain files are never written. Keys use the original grammar. */
static inline bool z3_free_key(const char *key,char domain[40]){
 if(!key)return false;
 size_t n=strcspn(key,".");
 if(n<1||n>38||key[0]<'a'||key[0]>'z'||strspn(key,"abcdefghijklmnopqrstuvwxyz0123456789_")!=n)return false;
 memcpy(domain,key,n);domain[n]=0;
 if(!key[n])return true;
 const char *suffix=key+n+1;size_t len=strlen(suffix);
 return len&&len<=100&&strlen(key)<128&&strspn(suffix,"abcdefghijklmnopqrstuvwxyz0123456789_-")==len;
}
static inline bool z3_free_domain_supported(const char *d){
 static const char *const names[]={"light","climate","fan","cover","switch","input_boolean","sensor","binary_sensor","number","input_number","select","input_select","text","device_tracker","person","sun","event","update","media_player","humidifier","water_heater","vacuum","lock","clock","weather"};
 if(!d)return false;
 for(size_t i=0;i<sizeof names/sizeof names[0];i++)if(!strcmp(d,names[i]))return true;
 return false;
}
static inline bool z3_free_validate(yyjson_val *root){
 yyjson_val *map=yyjson_obj_get(root,Z3_FREE_OVERRIDES);
 if(!yyjson_is_obj(root))return false;
 if(!map)return true;
 if(!yyjson_is_obj(map)||yyjson_obj_size(map)>Z3_FREE_OVERRIDE_LIMIT)return false;
 z3_free_card_t *model=malloc(sizeof *model);if(!model)return false;
 bool ok=true;yyjson_obj_iter it=yyjson_obj_iter_with(map);yyjson_val *k;
 while(ok&&(k=yyjson_obj_iter_next(&it))){
  char domain[40];const char *key=yyjson_get_str(k);yyjson_val *v=yyjson_obj_iter_get_val(k);
  if(!key||strlen(key)!=yyjson_get_len(k)||!z3_free_key(key,domain)||!z3_free_domain_supported(domain)||!yyjson_is_obj(v)||yyjson_obj_get(v,"revision")||yyjson_obj_get(v,"source")||yyjson_obj_get(v,"ok")||yyjson_obj_get(v,"read_only")||yyjson_obj_get(v,"scope")||yyjson_obj_get(v,"layout_revision")){ok=false;break;}
  const char *declared=yyjson_get_str(yyjson_obj_get(v,"domain"));
  if(!declared||strcmp(declared,domain)||yyjson_get_len(yyjson_obj_get(v,"domain"))!=strlen(declared)||yyjson_obj_get(v,"cards")){ok=false;break;}
  size_t n=0;char *raw=yyjson_val_write(v,0,&n);
  ok=raw&&n<=Z3_FREE_OVERRIDE_BYTES&&!z3_free_card_parse(raw,n,domain,model,NULL,0)&&!strcmp(model->domain,domain)&&model->count<=32;free(raw);
 }
 free(model);return ok;
}
/* Entity override > domain override > immutable packaged template. */
static inline yyjson_val *z3_free_lookup(yyjson_val *root,const char *domain,const char *entity,bool *specific){
 yyjson_val *map=yyjson_obj_get(root,Z3_FREE_OVERRIDES);*specific=false;
 if(entity&&*entity){char d[40];if(z3_free_key(entity,d)&&!strcmp(d,domain)&&strchr(entity,'.')){yyjson_val *v=yyjson_obj_get(map,entity);if(v){*specific=true;return v;}}}
 return yyjson_obj_get(map,domain);
}
#endif

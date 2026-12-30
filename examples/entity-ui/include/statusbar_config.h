#ifndef Z3_STATUSBAR_CONFIG_H
#define Z3_STATUSBAR_CONFIG_H
#include "yyjson.h"
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#define Z3_STATUSBAR "statusbar_config"
static const char *const z3_sb_tags[]={"temp","hum","pm25","co2","hcho"};
static const char *const z3_sb_icons[]={"temp","humidity","particles","co2","flask"};
static const char *const z3_sb_names[]={"室内温度","室内湿度","PM2.5","二氧化碳","甲醛"};
static const char *const z3_sb_flags[]={"show_clock","show_date","show_ha","show_wifi","show_bluetooth","show_cloud","show_eth","show_zigbee","show_bell"};
static inline bool z3_sb_bool(yyjson_val *v){return yyjson_is_bool(v)||(yyjson_is_int(v)&&(yyjson_get_int(v)==0||yyjson_get_int(v)==1));}
static inline bool z3_sb_on(yyjson_val *v){return !v||yyjson_is_true(v)||(yyjson_is_int(v)&&yyjson_get_int(v)==1);}
static inline bool z3_sb_text(yyjson_val *v,size_t cap){const char *s=yyjson_get_str(v);if(!s||strlen(s)!=yyjson_get_len(v)||strlen(s)>=cap)return false;for(;*s;s++)if((unsigned char)*s<32||*s=='"'||*s=='\\')return false;return true;}
static inline int z3_sb_icon(const char *s){for(int i=0;i<5;i++)if(s&&!strcmp(s,z3_sb_icons[i]))return i;return -1;}
static inline bool z3_sb_validate(yyjson_val *o){if(!yyjson_is_obj(o)||yyjson_obj_size(o)>29)return false;yyjson_obj_iter it=yyjson_obj_iter_with(o);yyjson_val *k;while((k=yyjson_obj_iter_next(&it))){const char *key=yyjson_get_str(k);yyjson_val *v=yyjson_obj_iter_get_val(k);if(!key||strlen(key)!=yyjson_get_len(k)||yyjson_obj_get(o,key)!=v)return false;bool found=false;for(int i=0;i<9;i++)if(!strcmp(key,z3_sb_flags[i])){if(!z3_sb_bool(v))return false;found=true;break;}for(int i=0;i<5&&!found;i++){char b[32];snprintf(b,sizeof b,"%s_en",z3_sb_tags[i]);if(!strcmp(key,b)){if(!z3_sb_bool(v))return false;found=true;break;}snprintf(b,sizeof b,"%s_entity",z3_sb_tags[i]);if(!strcmp(key,b)){if(!z3_sb_text(v,160))return false;found=true;break;}snprintf(b,sizeof b,"%s_name",z3_sb_tags[i]);if(!strcmp(key,b)){if(!z3_sb_text(v,48))return false;found=true;break;}snprintf(b,sizeof b,"%s_icon",z3_sb_tags[i]);if(!strcmp(key,b)){if(!z3_sb_text(v,24)||z3_sb_icon(yyjson_get_str(v))<0)return false;found=true;break;}}if(!found)return false;}return true;}
static inline yyjson_val *z3_sb_slot(yyjson_val *o,int i,const char *suffix){char k[32];snprintf(k,sizeof k,"%s_%s",z3_sb_tags[i],suffix);return yyjson_obj_get(o,k);}
#endif

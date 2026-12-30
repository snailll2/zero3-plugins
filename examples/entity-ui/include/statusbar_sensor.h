#ifndef Z3_STATUSBAR_SENSOR_H
#define Z3_STATUSBAR_SENSOR_H
#include "z3/runtime.h"
#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define Z3_STATUSBAR_SENSOR_SLOTS 5u

static inline int z3_sb_sensor_contains(const char *hay,const char *needle){
 if(!hay||!needle||!*needle)return 0;
 for(;*hay;hay++){
  const unsigned char *a=(const unsigned char *)hay,*b=(const unsigned char *)needle;
  while(*a&&*b&&tolower(*a)==tolower(*b)){a++;b++;}
  if(!*b)return 1;
 }
 return 0;
}
static inline int z3_sb_sensor_skip(const z3_resource *r){
 static const char *const skip[]={"board_temperature","board_temp","s1e_","cpu","battery","device_temperature","set_temperature","temperature_setpoint","target_temperature","target_temp","desired_temperature","requested_temperature","setpoint","motherboard","processor",NULL};
 for(size_t i=0;skip[i];i++)if(z3_sb_sensor_contains(r->id,skip[i])||z3_sb_sensor_contains(r->name,skip[i]))return 1;
 return 0;
}
static inline int z3_sb_sensor_matches(const z3_resource *r,unsigned slot){
 static const char *const needles[Z3_STATUSBAR_SENSOR_SLOTS][5]={
  {"temperature","indoor_temp","室内温度",NULL,NULL},
  {"humidity","湿度",NULL,NULL,NULL},
  {"pm25","pm2_5","pm2.5","颗粒物",NULL},
  {"co2","carbon_dioxide","二氧化碳",NULL,NULL},
  {"hcho","formaldehyde","甲醛",NULL,NULL}
 };
 if(!r||slot>=Z3_STATUSBAR_SENSOR_SLOTS||strcmp(r->type,"sensor")||z3_sb_sensor_skip(r))return 0;
 for(size_t i=0;i<5&&needles[slot][i];i++)
  if(z3_sb_sensor_contains(r->id,needles[slot][i])||z3_sb_sensor_contains(r->name,needles[slot][i]))return 1;
 return 0;
}
static inline int z3_sb_sensor_value_valid(const z3_resource *r,unsigned slot){
 static const double low[Z3_STATUSBAR_SENSOR_SLOTS]={-50,0,0,0,0};
 static const double high[Z3_STATUSBAR_SENSOR_SLOTS]={85,100,5000,100000,1000};
 const z3_value *v=r?z3_resource_field(r,"state_text"):NULL;
 if(!r||r->quality!=Z3_VALID||!v||v->kind!=Z3_V_STRING||!v->as.text[0]||strlen(v->as.text)>13)return 0;
 if(!strcmp(v->as.text,"unknown")||!strcmp(v->as.text,"unavailable")||!strcmp(v->as.text,"none")||!strcmp(v->as.text,"off"))return 0;
 char *end=NULL;double n=strtod(v->as.text,&end);if(end==v->as.text||!isfinite(n)||n<low[slot]||n>high[slot])return 0;
 while(*end&&isspace((unsigned char)*end))end++;
 return !*end;
}
/* First valid matching sensor wins, preserving original ZERO3 ordering. Empty
 * explicit IDs are automatic; callers must never override an explicit binding. */
static inline int z3_sb_sensor_select(z3_runtime *rt,char ids[Z3_STATUSBAR_SENSOR_SLOTS][Z3_RESOURCE_ID_CAP]){
 if(!rt||!ids)return Z3_INVALID;
 memset(ids,0,Z3_STATUSBAR_SENSOR_SLOTS*Z3_RESOURCE_ID_CAP);
 size_t total=z3_runtime_resource_count(rt);z3_resource *r=malloc(sizeof *r);if(!r)return Z3_FAILED;
 for(size_t i=0;i<total;i++){
  if(z3_runtime_resource_at(rt,i,r))continue;
  for(unsigned slot=0;slot<Z3_STATUSBAR_SENSOR_SLOTS;slot++)
   if(!ids[slot][0]&&z3_sb_sensor_matches(r,slot)&&z3_sb_sensor_value_valid(r,slot)&&strlen(r->id)<Z3_RESOURCE_ID_CAP)
    strcpy(ids[slot],r->id);
 }
 free(r);return Z3_OK;
}
#endif

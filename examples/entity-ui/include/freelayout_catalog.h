#ifndef Z3_FREELAYOUT_CATALOG_H
#define Z3_FREELAYOUT_CATALOG_H
#include "z3/widget_factory.h"
#include <string.h>
/* Annotate only factories that actually registered in the legacy host scope.
 * The statusbar.* entries are region widgets for the borrowed status strip. */
static inline int z3_freelayout_annotate_catalog(z3_widget_registry *r){
 static const struct {const char *id;z3_widget_metadata meta;} defs[]={
#define Z3_FREELAYOUT_FACTORY(n,t,i,c,k) {"smarthome." #n,{t,i,c,Z3_WIDGET_REGION_CONTENT,k,1,1}},
#include "freelayout_factories.def"
#undef Z3_FREELAYOUT_FACTORY
  {"statusbar.clock",{"时钟","clock","状态栏",Z3_WIDGET_REGION_STATUS,Z3_WIDGET_MOUNT_NATIVE,2,1}},
  {"statusbar.sensor",{"传感器","gauge","状态栏",Z3_WIDGET_REGION_STATUS,Z3_WIDGET_MOUNT_NATIVE,3,1}},
  {"statusbar.connection",{"连接状态","link","状态栏",Z3_WIDGET_REGION_STATUS,Z3_WIDGET_MOUNT_NATIVE,4,1}},
  {"statusbar.text",{"文本","type","状态栏",Z3_WIDGET_REGION_STATUS,Z3_WIDGET_MOUNT_NATIVE,2,1}},
 };
 if(!r)return Z3_INVALID;
 for(size_t j=0;j<z3_widgets_count(r);j++){
  z3_widget_catalog_entry e;int rc=z3_widgets_catalog_at(r,j,&e);if(rc)return rc;
  if(e.package_id||strcmp(e.renderer_id,"lvgl9"))continue;
  for(size_t i=0;i<sizeof defs/sizeof defs[0];i++)if(!strcmp(e.component_id,defs[i].id)){
   if(!strncmp(e.component_id,"smarthome.",10)&&(!e.resource_type||strcmp(e.resource_type,defs[i].id+10)))return Z3_INVALID;
   rc=z3_widgets_metadata_set(r,j,&defs[i].meta);if(rc)return rc;break;
  }
 }
 return Z3_OK;
}
#endif

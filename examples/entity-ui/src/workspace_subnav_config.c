#include "workspace_subnav_config.h"
#include "free_card_overrides.h"
#include <string.h>

static bool bounded_text(yyjson_val *v,size_t max,bool required){
 const char *s=yyjson_get_str(v);if(!s)return !v&&!required;
 size_t n=yyjson_get_len(v);return n==strlen(s)&&n<max&&(!required||n>0);
}
static bool local_id(const char *s){
 if(!s)return false;
 size_t n=strlen(s);
 return n>0&&n<=37&&strspn(s,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")==n;
}
static bool icon_id(const char *s){
 if(!s||!*s)return true;
 size_t n=strlen(s);
 return n<Z3_ID_SIZE&&strspn(s,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")==n;
}
static bool package_id(const char *s){
 if(!s)return false;
 size_t n=strlen(s);
 return n>0&&n<32&&s[0]>='a'&&s[0]<='z'&&
  strspn(s,"abcdefghijklmnopqrstuvwxyz0123456789_-")==n;
}
static bool provider_component(const char *s){
 if(!s)return false;
 size_t n=strlen(s);
 return n>0&&n<Z3_ID_SIZE&&
  strspn(s,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.-")==n;
}
static bool keys_allowed(yyjson_val *object,const char *const *allowed,size_t count){
 yyjson_obj_iter iter=yyjson_obj_iter_with(object);yyjson_val *key;uint64_t seen=0;
 while((key=yyjson_obj_iter_next(&iter))){
  const char *name=yyjson_get_str(key);bool found=false;
  if(!name)return false;
  for(size_t i=0;i<count;i++)if(!strcmp(name,allowed[i])){uint64_t bit=UINT64_C(1)<<i;if(seen&bit)return false;seen|=bit;found=true;break;}
  if(!found)return false;
 }
 return true;
}
/* Canonical pages are independent FreeLayout documents or signed provider
 * references. Legacy filter menus remain readable, never mixed with pages. */
static int validate_page_layout(yyjson_val *layout){
 static const char *const keys[]={"grid","components"};
 if(!yyjson_is_obj(layout)||yyjson_obj_size(layout)!=2||!keys_allowed(layout,keys,2))return Z3_INVALID;
 yyjson_val *g=yyjson_obj_get(layout,"grid"),*cards=yyjson_obj_get(layout,"components");
 static const char *const gkeys[]={"cols","rows","gap"};
 if(!yyjson_is_obj(g)||yyjson_obj_size(g)!=3||!keys_allowed(g,gkeys,3)||!yyjson_is_arr(cards)||yyjson_arr_size(cards)>24)return Z3_INVALID;
 yyjson_val *cv=yyjson_obj_get(g,"cols"),*rv=yyjson_obj_get(g,"rows"),*gv=yyjson_obj_get(g,"gap");
 if(!yyjson_is_uint(cv)||!yyjson_is_uint(rv)||!yyjson_is_uint(gv))return Z3_INVALID;
 uint64_t cols=yyjson_get_uint(cv),rows=yyjson_get_uint(rv),gap=yyjson_get_uint(gv);
 if(!cols||cols>8||!rows||rows>8||gap>32)return Z3_INVALID;
 uint64_t occupied=0;const char *ids[24]={0};
 for(size_t i=0;i<yyjson_arr_size(cards);i++){
  yyjson_val *c=yyjson_arr_get(cards,i),*id=yyjson_obj_get(c,"id"),*type=yyjson_obj_get(c,"type");
  if(!yyjson_is_obj(c)||!bounded_text(id,32,true)||!bounded_text(type,32,true))return Z3_INVALID;
  ids[i]=yyjson_get_str(id);for(size_t j=0;j<i;j++)if(!strcmp(ids[i],ids[j]))return Z3_CONFLICT;
  const char *const pos[]={"col","row","w","h"};uint64_t v[4];
  for(size_t j=0;j<4;j++){yyjson_val *x=yyjson_obj_get(c,pos[j]);if(!yyjson_is_uint(x)||yyjson_get_uint(x)>8)return Z3_INVALID;v[j]=yyjson_get_uint(x);}
  if(!v[2]||!v[3]||v[0]+v[2]>cols||v[1]+v[3]>rows)return Z3_INVALID;
  for(uint64_t y=v[1];y<v[1]+v[3];y++)for(uint64_t x=v[0];x<v[0]+v[2];x++){
   uint64_t bit=UINT64_C(1)<<(y*cols+x);if(occupied&bit)return Z3_CONFLICT;occupied|=bit;
  }
 }
 return Z3_OK;
}
yyjson_val *z3_content_menu_items(yyjson_val *screen){
 yyjson_val *pages=yyjson_obj_get(screen,"content_pages");
 return yyjson_obj_get(pages?pages:yyjson_obj_get(screen,"subnav"),"items");
}
static int validate_screen(yyjson_val *screen,size_t *global_items){
 if(!yyjson_is_obj(screen))return Z3_INVALID;
 size_t page_keys=0,subnav_keys_count=0,ki,km;yyjson_val *key,*val;
 yyjson_obj_foreach(screen,ki,km,key,val){(void)val;const char *k=yyjson_get_str(key);if(!k)continue;if(!strcmp(k,"content_pages"))page_keys++;if(!strcmp(k,"subnav"))subnav_keys_count++;}
 if(page_keys>1||subnav_keys_count>1)return Z3_CONFLICT;
 yyjson_val *pages=yyjson_obj_get(screen,"content_pages"),*subnav=yyjson_obj_get(screen,"subnav");
 bool canonical=pages!=NULL;if(canonical&&subnav)return Z3_CONFLICT;
 if(canonical)subnav=pages;
 if(!subnav)return Z3_OK;
 static const char *const subnav_keys[]={"enabled","items"};
 if(!yyjson_is_obj(subnav)||yyjson_obj_size(subnav)>2||!keys_allowed(subnav,subnav_keys,2))return Z3_INVALID;
 yyjson_val *enabled=yyjson_obj_get(subnav,"enabled"),*items=yyjson_obj_get(subnav,"items");
 if(!yyjson_is_bool(enabled))return Z3_INVALID;
 if(!yyjson_get_bool(enabled)){
  if(canonical)return Z3_INVALID;
  if(items&&(!yyjson_is_arr(items)||yyjson_arr_size(items)>12))return Z3_INVALID;
  return Z3_OK;
 }
 if(!yyjson_is_arr(items)||!yyjson_arr_size(items)||yyjson_arr_size(items)>12)return Z3_LIMIT;
 yyjson_val *custom=yyjson_obj_get(screen,"content_region");
 const char *package=yyjson_get_str(yyjson_obj_get(custom,"package"));
 if(package&&*package)return Z3_UNSUPPORTED;
 char ids[12][38]={{0}};size_t defaults=0,active_count=0;
 for(size_t i=0;i<yyjson_arr_size(items);i++){
  yyjson_val *item=yyjson_arr_get(items,i);
  static const char *const item_keys[]={"id","label","filter","provider","icon","order","visible","enabled","default","layout"};
  if(!yyjson_is_obj(item)||yyjson_obj_size(item)>10||!keys_allowed(item,item_keys,10))return Z3_INVALID;
  yyjson_val *idv=yyjson_obj_get(item,"id"),*label=yyjson_obj_get(item,"label");
  yyjson_val *filter=yyjson_obj_get(item,"filter"),*provider=yyjson_obj_get(item,"provider");
  yyjson_val *layout=yyjson_obj_get(item,"layout");
  if(!bounded_text(idv,38,true)||!bounded_text(label,96,true)||
     ((!!filter+!!provider+!!layout)!=1)||(canonical&&filter)||(!canonical&&layout))return Z3_INVALID;
  const char *id=yyjson_get_str(idv);
  if(!local_id(id))return Z3_INVALID;
  if(layout){int rc=validate_page_layout(layout);if(rc)return rc;}
  else if(filter){
   if(!bounded_text(filter,64,true))return Z3_INVALID;
   const char *domain=yyjson_get_str(filter);
   if(strcmp(domain,"*")&&!z3_free_domain_supported(domain))return Z3_INVALID;
  }else{
   static const char *const provider_keys[]={"package","component","plugin_config"};
   if(!yyjson_is_obj(provider)||yyjson_obj_size(provider)<2||yyjson_obj_size(provider)>3||
      !keys_allowed(provider,provider_keys,3)||
      (yyjson_obj_get(provider,"plugin_config")&&!yyjson_is_obj(yyjson_obj_get(provider,"plugin_config"))))return Z3_INVALID;
   yyjson_val *package=yyjson_obj_get(provider,"package");
   yyjson_val *component=yyjson_obj_get(provider,"component");
   if(!bounded_text(package,32,true)||!bounded_text(component,Z3_ID_SIZE,true)||
      !package_id(yyjson_get_str(package))||
      !provider_component(yyjson_get_str(component)))return Z3_INVALID;
  }
  for(size_t j=0;j<i;j++)if(!strcmp(ids[j],id))return Z3_CONFLICT;
  memcpy(ids[i],id,strlen(id)+1);
  yyjson_val *icon=yyjson_obj_get(item,"icon"),*order=yyjson_obj_get(item,"order");
  yyjson_val *visible=yyjson_obj_get(item,"visible"),*item_enabled=yyjson_obj_get(item,"enabled"),*is_default=yyjson_obj_get(item,"default");
  if((icon&&(!bounded_text(icon,Z3_ID_SIZE,false)||!icon_id(yyjson_get_str(icon))))||
     (order&&(!yyjson_is_uint(order)||yyjson_get_uint(order)>UINT16_MAX))||
     (visible&&!yyjson_is_bool(visible))||(item_enabled&&!yyjson_is_bool(item_enabled))||
     (is_default&&!yyjson_is_bool(is_default)))return Z3_INVALID;
  if((!visible||yyjson_get_bool(visible))&&(!item_enabled||yyjson_get_bool(item_enabled)))active_count++;
  if(is_default&&yyjson_get_bool(is_default)){
   defaults++;
   if((visible&&!yyjson_get_bool(visible))||(item_enabled&&!yyjson_get_bool(item_enabled)))return Z3_INVALID;
  }
  (*global_items)++;
  if(*global_items>24)return Z3_LIMIT;
 }
 return defaults>1?Z3_CONFLICT:(canonical&&(!active_count||defaults!=1)?Z3_INVALID:Z3_OK);
}

int z3_workspace_subnav_validate_root(yyjson_val *root){
 if(!yyjson_is_obj(root))return Z3_INVALID;
 yyjson_val *screens=yyjson_obj_get(root,"screens");
 if(!yyjson_is_arr(screens))return Z3_INVALID;
 size_t global_items=0;
 for(size_t i=0;i<yyjson_arr_size(screens);i++){
  int rc=validate_screen(yyjson_arr_get(screens,i),&global_items);if(rc)return rc;
 }
 return Z3_OK;
}

/* The Content controller owns selection; no z3_workspace_router_* call is
 * made here. Reuse the original bounded schema and deterministic sort. */
#include <stdio.h>
#include <stdlib.h>
static int menu_compare(const void *a,const void *b){
 const z3_workspace_route *x=a,*y=b;
 if(x->order!=y->order)return x->order<y->order?-1:1;
 return strcmp(x->id,y->id);
}
int z3_content_menu_build(yyjson_val *screen,const char *root_id,
                          const char *preferred,bool strict,z3_content_menu *out){
 if(!yyjson_is_obj(screen)||!root_id||!*root_id||!out||strlen(root_id)>=Z3_ID_SIZE)return Z3_INVALID;
 memset(out,0,sizeof *out);out->selected=SIZE_MAX;
 size_t total=0;int rc=validate_screen(screen,&total);if(rc)return rc;
 yyjson_val *subnav=yyjson_obj_get(screen,"content_pages");if(!subnav)subnav=yyjson_obj_get(screen,"subnav");
 if(!yyjson_get_bool(yyjson_obj_get(subnav,"enabled")))return strict?Z3_NOT_FOUND:Z3_OK;
 yyjson_val *items=yyjson_obj_get(subnav,"items");size_t i,max;yyjson_val *item;
 yyjson_arr_foreach(items,i,max,item){
  yyjson_val *visible=yyjson_obj_get(item,"visible"),*enabled=yyjson_obj_get(item,"enabled");
  if((visible&&!yyjson_get_bool(visible))||(enabled&&!yyjson_get_bool(enabled)))continue;
  if(out->count>=Z3_CONTENT_MENU_MAX)return Z3_LIMIT;
  const char *item_id=yyjson_get_str(yyjson_obj_get(item,"id")),*item_label=yyjson_get_str(yyjson_obj_get(item,"label"));
  if(!item_id||!item_label)return Z3_INVALID;
  z3_workspace_route *v=&out->items[out->count++];
  int n=snprintf(v->id,sizeof v->id,"%s.%s",root_id,item_id);
  if(n<0||(size_t)n>=sizeof v->id)return Z3_LIMIT;
  snprintf(v->parent_id,sizeof v->parent_id,"%s",root_id);
  snprintf(v->title,sizeof v->title,"%s",item_label);
  const char *icon=yyjson_get_str(yyjson_obj_get(item,"icon"));if(icon)snprintf(v->icon,sizeof v->icon,"%s",icon);
  yyjson_val *order=yyjson_obj_get(item,"order");v->order=(uint16_t)(order?yyjson_get_uint(order):i);
  v->flags=Z3_ROUTE_VISIBLE;if(yyjson_get_bool(yyjson_obj_get(item,"default")))v->flags|=Z3_ROUTE_DEFAULT;
  yyjson_val *filter=yyjson_obj_get(item,"filter"),*provider=yyjson_obj_get(item,"provider");
  v->kind=provider?Z3_ROUTE_PROVIDER:filter?Z3_ROUTE_FILTER:Z3_ROUTE_PAGE;
  snprintf(v->target,sizeof v->target,"%s",provider?yyjson_get_str(yyjson_obj_get(provider,"package")):filter?yyjson_get_str(filter):"freelayout");
 }
 qsort(out->items,out->count,sizeof out->items[0],menu_compare);
 if(preferred&&*preferred)for(i=0;i<out->count;i++)if(!strcmp(out->items[i].id,preferred)){out->selected=i;return Z3_OK;}
 if(strict)return Z3_NOT_FOUND;
 if(out->count){out->selected=0;for(i=0;i<out->count;i++)if(out->items[i].flags&Z3_ROUTE_DEFAULT){out->selected=i;break;}}
 return Z3_OK;
}

/* Project one selected page into the existing parser/instance envelope. Never
 * persist this projection: the original document remains the authority. */
int z3_content_page_project(yyjson_val *root,size_t screen_index,const char *page_id,char **out,size_t *len){
 if(!out||!len||!page_id)return Z3_INVALID;
 *out=NULL;*len=0;
 yyjson_val *screen=yyjson_arr_get(yyjson_obj_get(root,"screens"),screen_index);
 yyjson_val *pages=yyjson_obj_get(screen,"content_pages");if(!pages)return Z3_NOT_FOUND;
 yyjson_val *items=yyjson_obj_get(pages,"items"),*item;size_t i,m;
 yyjson_arr_foreach(items,i,m,item){
  const char *id=yyjson_get_str(yyjson_obj_get(item,"id"));if(!id||strcmp(id,page_id))continue;
  yyjson_val *layout=yyjson_obj_get(item,"layout");if(!layout)return Z3_NOT_FOUND;
  int rc=validate_page_layout(layout);if(rc)return rc;
  yyjson_mut_doc *doc=yyjson_mut_doc_new(NULL);if(!doc)return Z3_FAILED;
  yyjson_mut_val *r=yyjson_val_mut_copy(doc,root);yyjson_mut_doc_set_root(doc,r);
  yyjson_mut_val *s=r?yyjson_mut_arr_get(yyjson_mut_obj_get(r,"screens"),screen_index):NULL;
  bool ok=s&&yyjson_mut_obj_put(s,yyjson_mut_str(doc,"grid"),yyjson_val_mut_copy(doc,yyjson_obj_get(layout,"grid")))&&yyjson_mut_obj_put(s,yyjson_mut_str(doc,"components"),yyjson_val_mut_copy(doc,yyjson_obj_get(layout,"components")));
  /* Strip all menu metadata from temporary parser input, but keep root settings. */
  if(ok){yyjson_mut_val *ss=yyjson_mut_obj_get(r,"screens");for(size_t j=0;j<yyjson_mut_arr_size(ss);j++){yyjson_mut_val *x=yyjson_mut_arr_get(ss,j);yyjson_mut_obj_remove_key(x,"content_pages");yyjson_mut_obj_remove_key(x,"subnav");}}
  if(ok)*out=yyjson_mut_write(doc,0,len);
  yyjson_mut_doc_free(doc);return *out?Z3_OK:Z3_FAILED;
 }
 return Z3_NOT_FOUND;
}

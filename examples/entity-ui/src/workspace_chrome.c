#include "workspace_chrome.h"
#include <string.h>
#include <limits.h>
static const char *keys[]={Z3_CHROME_STATUS,Z3_CHROME_NAV};
static bool str_eq(yyjson_val *v,const char *s){return yyjson_is_str(v)&&yyjson_get_len(v)==strlen(s)&&!memcmp(yyjson_get_str(v),s,strlen(s));}
static bool region_text(yyjson_val *v,char *out,size_t cap,bool package){
 const char *s=yyjson_get_str(v);size_t n=yyjson_get_len(v);
 if(!s||!n||n>=cap||strlen(s)!=n||(package&&(s[0]<'a'||s[0]>'z')))return false;
 for(size_t i=0;i<n;i++){
  char c=s[i];if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'||c=='-'||(!package&&((c>='A'&&c<='Z')||c=='.'))))return false;
 }
 memcpy(out,s,n+1);return true;
}
int z3_content_region_parse(yyjson_val *screen,z3_content_region_spec *out){
 if(!yyjson_is_obj(screen)||!out)return Z3_INVALID;
 z3_content_region_spec spec={0};yyjson_val *v=NULL,*k;unsigned seen=0;
 yyjson_obj_iter it=yyjson_obj_iter_with(screen);
 while((k=yyjson_obj_iter_next(&it)))if(str_eq(k,Z3_CHROME_REGION)){v=yyjson_obj_iter_get_val(k);seen++;}
 if(seen>1)return Z3_INVALID;
 if(v&&!yyjson_is_null(v)){
  if(!yyjson_is_obj(v)||yyjson_obj_size(v)<2||yyjson_obj_size(v)>3)return Z3_INVALID;
  bool a=false,b=false,config=false;it=yyjson_obj_iter_with(v);
  while((k=yyjson_obj_iter_next(&it))){yyjson_val *x=yyjson_obj_iter_get_val(k);
   if(str_eq(k,"package")&&!a){a=region_text(x,spec.package,sizeof spec.package,true);if(!a)return Z3_INVALID;}
   else if(str_eq(k,"component")&&!b){b=region_text(x,spec.component,sizeof spec.component,false);if(!b)return Z3_INVALID;}
   else if(str_eq(k,"plugin_config")&&!config&&yyjson_is_obj(x)){config=true;}
   else return Z3_INVALID;
  }
  if(!a||!b)return Z3_INVALID;
 }
 *out=spec;return Z3_OK;
}
int z3_content_region_for_screen(yyjson_val *root,const char *id,z3_content_region_spec *out){
 if(!id||!out)return Z3_INVALID;
 yyjson_val *a=yyjson_obj_get(root,"screens"),*s;size_t i,n;
 yyjson_arr_foreach(a,i,n,s){if(str_eq(yyjson_obj_get(s,"id"),id))return z3_content_region_parse(s,out);}
 return Z3_NOT_FOUND;
}
int z3_chrome_parse(yyjson_val *screen,z3_chrome_flags *out){
 if(!yyjson_is_obj(screen)||!out)return Z3_INVALID;
 z3_chrome_flags f={true,true};bool seen[2]={0};yyjson_obj_iter it=yyjson_obj_iter_with(screen);yyjson_val *k;
 while((k=yyjson_obj_iter_next(&it)))for(unsigned i=0;i<2;i++)if(str_eq(k,keys[i])){
  yyjson_val *v=yyjson_obj_iter_get_val(k);if(seen[i]||!yyjson_is_bool(v))return Z3_INVALID;
  seen[i]=true;if(i==0)f.status=yyjson_get_bool(v);else f.nav=yyjson_get_bool(v);
 }
 *out=f;return Z3_OK;
}
int z3_chrome_status_height(yyjson_val *root,int *height){
 if(!yyjson_is_obj(root)||!height)return Z3_INVALID;
 *height=0;
 yyjson_obj_iter it=yyjson_obj_iter_with(root);yyjson_val *key;
 while((key=yyjson_obj_iter_next(&it)))if(str_eq(key,Z3_CHROME_HEIGHT)){
  yyjson_val *v=yyjson_obj_iter_get_val(key);
  uint64_t px=yyjson_get_uint(v);
  if(*height||!yyjson_is_uint(v)||px<Z3_CHROME_HEIGHT_MIN||px>Z3_CHROME_HEIGHT_MAX)return Z3_INVALID;
  *height=(int)px;
 }
 return Z3_OK;
}
int z3_chrome_validate(yyjson_val *root){
 int height;if(z3_chrome_status_height(root,&height))return Z3_INVALID;
 yyjson_val *a=yyjson_obj_get(root,"screens");if(!yyjson_is_arr(a)||!yyjson_arr_size(a)||yyjson_arr_size(a)>8)return Z3_INVALID;
 yyjson_obj_iter it=yyjson_obj_iter_with(root);yyjson_val *key;unsigned screens=0;while((key=yyjson_obj_iter_next(&it)))if(str_eq(key,"screens"))screens++;if(screens!=1)return Z3_INVALID;
 size_t i,n;yyjson_val *s;yyjson_arr_foreach(a,i,n,s){z3_chrome_flags f;z3_content_region_spec region;if(z3_chrome_parse(s,&f)||z3_content_region_parse(s,&region))return Z3_INVALID;}return Z3_OK;
}
int z3_chrome_for_screen(yyjson_val *root,const char *id,z3_chrome_flags *out){
 if(!id||!out)return Z3_INVALID;
 yyjson_val *a=yyjson_obj_get(root,"screens"),*s;size_t i,n;yyjson_arr_foreach(a,i,n,s){if(str_eq(yyjson_obj_get(s,"id"),id))return z3_chrome_parse(s,out);}return Z3_NOT_FOUND;
}
int z3_chrome_preserve(yyjson_doc *incoming,yyjson_doc *old,yyjson_mut_doc **copy){
 if(!incoming||!old||!copy)return Z3_INVALID;
 yyjson_val *a=yyjson_obj_get(yyjson_doc_get_root(incoming),"screens"),*b=yyjson_obj_get(yyjson_doc_get_root(old),"screens");
 if(z3_chrome_validate(yyjson_doc_get_root(incoming))||z3_chrome_validate(yyjson_doc_get_root(old)))return Z3_INVALID;
 size_t i,n,j,m;yyjson_val *s,*o;
 yyjson_arr_foreach(a,i,n,s){yyjson_val *idv=yyjson_obj_get(s,"id");const char *id=yyjson_get_str(idv);if(!id||strlen(id)!=yyjson_get_len(idv))continue;
  yyjson_arr_foreach(b,j,m,o){if(!str_eq(yyjson_obj_get(o,"id"),id))continue;
   for(unsigned k=0;k<3;k++){const char *key=k<2?keys[k]:Z3_CHROME_REGION;yyjson_val *v=yyjson_obj_get(o,key);if(!v||yyjson_obj_get(s,key))continue;
    if(!*copy)*copy=yyjson_doc_mut_copy(incoming,NULL);
    yyjson_mut_val *dest=*copy?yyjson_mut_arr_get(yyjson_mut_obj_get(yyjson_mut_doc_get_root(*copy),"screens"),i):NULL;
    yyjson_mut_val *value=dest?yyjson_val_mut_copy(*copy,v):NULL;
    if(!value||!yyjson_mut_obj_add_val(*copy,dest,key,value))return Z3_FAILED;
   }break;
  }
 }return Z3_OK;
}
/* Baseline rectangles are bounded logical pixels from one parent. Reject
 * unsupported Editor geometry instead of moving or clipping an unrelated UI. */
static bool inside(z3_rect b,z3_rect r){return b.x==0&&b.y==0&&b.width>0&&b.height>0&&r.x>=0&&r.y>=0&&r.width>0&&r.height>0&&r.width<=b.width-r.x&&r.height<=b.height-r.y;}
static z3_rect shifted(z3_rect r,z3_rect old,z3_rect now){return (z3_rect){r.x+now.x-old.x,r.y+now.y-old.y,r.width+now.width-old.width,r.height+now.height-old.height};}
int z3_chrome_plan(const z3_chrome_geometry *g,z3_chrome_flags f,z3_chrome_geometry *out){
 if(!g||!out)return Z3_INVALID;
 if(f.status&&f.nav){*out=*g;return Z3_OK;}
 z3_rect b=g->bounds,s=g->status,n=g->nav,c=g->content;
 if(b.width>16384||b.height>16384||!inside(b,s)||!inside(b,n)||!inside(b,c)||n.x+n.width>c.x||s.y+s.height>c.y||s.y!=0)return Z3_UNSUPPORTED;
 bool nav_first=s.x>=n.x+n.width;
 if(!nav_first&&s.y+s.height>n.y)return Z3_UNSUPPORTED;
 if(nav_first&&n.y> s.y)return Z3_UNSUPPORTED;
 unsigned nav_extent=(unsigned)(c.x-n.x),status_extent=(unsigned)s.height;
 if(nav_extent==0||nav_extent>=(unsigned)b.width)return Z3_UNSUPPORTED;
 z3_region_spec spec[3]={{"status","statusbar",Z3_REGION_TOP,true,status_extent},{"nav","navigation",Z3_REGION_LEFT,true,nav_extent},{"content","freelayout",Z3_REGION_FILL,true,0}};
 if(nav_first){z3_region_spec tmp=spec[0];spec[0]=spec[1];spec[1]=tmp;}
 z3_workspace_plan original,next;int rc=z3_workspace_layout(spec,3,&b,1,1,&original);if(rc)return rc;
 for(unsigned i=0;i<2;i++)spec[i].enabled=!strcmp(spec[i].id,"nav")?f.nav:f.status;
 rc=z3_workspace_layout(spec,3,&b,1,1,&next);if(rc)return rc;
 z3_chrome_geometry result=*g;
 for(size_t i=0;i<next.count;i++)for(size_t j=0;j<original.count;j++)if(!strcmp(next.regions[i].spec.id,original.regions[j].spec.id)){
  z3_rect *r=!strcmp(next.regions[i].spec.id,"nav")?&result.nav:!strcmp(next.regions[i].spec.id,"status")?&result.status:&result.content;
  *r=shifted(*r,original.regions[j].rect,next.regions[i].rect);if(!inside(b,*r))return Z3_UNSUPPORTED;
 }
 *out=result;return Z3_OK;
}
int z3_chrome_plan_sized(const z3_chrome_geometry *g,z3_chrome_flags f,int height,z3_chrome_geometry *out){
 if(height&&(height<Z3_CHROME_HEIGHT_MIN||height>Z3_CHROME_HEIGHT_MAX))return Z3_INVALID;
 z3_chrome_geometry plan;
 int rc=z3_chrome_plan(g,f,&plan);if(rc)return rc;
 if(height)plan.status.height=height;
 if(f.status&&height&&height!=g->status.height){
  int delta=height-g->status.height;
  plan.content.y+=delta;plan.content.height-=delta;
  if(f.nav&&g->nav.y>=g->status.y+g->status.height){
   plan.nav.y+=delta;plan.nav.height-=delta;
  }
  if(!inside(plan.bounds,plan.status)||!inside(plan.bounds,plan.content)||(f.nav&&!inside(plan.bounds,plan.nav)))return Z3_UNSUPPORTED;
 }
 *out=plan;return Z3_OK;
}

#include "workspace_chrome.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void same(z3_rect r,int x,int y,int w,int h){assert(r.x==x&&r.y==y&&r.width==w&&r.height==h);}
static yyjson_doc *parse(const char *s){yyjson_doc *d=yyjson_read(s,strlen(s),0);assert(d);return d;}
int main(void){
 z3_chrome_geometry g={{0,0,1024,600},{0,0,1024,84},{16,100,80,484},{112,100,896,484}},r;
 assert(!z3_chrome_plan(&g,(z3_chrome_flags){true,true},&r));assert(!memcmp(&g,&r,sizeof g));
 assert(!z3_chrome_plan(&g,(z3_chrome_flags){false,true},&r));same(r.nav,16,16,80,568);same(r.content,112,16,896,568);
 assert(!z3_chrome_plan(&g,(z3_chrome_flags){true,false},&r));same(r.status,0,0,1024,84);same(r.content,16,100,992,484);
 assert(!z3_chrome_plan(&g,(z3_chrome_flags){false,false},&r));same(r.content,16,16,992,568);
 assert(!z3_chrome_plan_sized(&g,(z3_chrome_flags){true,true},120,&r));
 same(r.status,0,0,1024,120);same(r.nav,16,136,80,448);same(r.content,112,136,896,448);
 assert(!z3_chrome_plan_sized(&g,(z3_chrome_flags){false,true},120,&r));same(r.content,112,16,896,568);
 assert(z3_chrome_plan_sized(&g,(z3_chrome_flags){true,true},161,&r)==Z3_INVALID);
 yyjson_doc *height_doc=parse("{\"screens\":[{}],\"statusbar_height\":96}");int status_height=0;
 assert(!z3_chrome_status_height(yyjson_doc_get_root(height_doc),&status_height)&&status_height==96);
 yyjson_doc_free(height_doc);
 z3_chrome_geometry small={{0,0,480,480},{80,0,400,48},{0,0,64,480},{80,64,384,400}};
 assert(!z3_chrome_plan(&small,(z3_chrome_flags){true,false},&r));same(r.status,0,0,480,48);same(r.content,0,64,464,400);
 assert(!z3_chrome_plan(&small,(z3_chrome_flags){false,true},&r));same(r.nav,0,0,64,480);same(r.content,80,16,384,448);
 g.nav.x=150;assert(z3_chrome_plan(&g,(z3_chrome_flags){false,false},&r)==Z3_UNSUPPORTED);
 yyjson_doc *d=parse("{\"screens\":[{\"id\":\"a\"},{\"id\":\"b\",\"statusbar_visible\":false,\"navigation_visible\":true}]}"),*old=parse("{\"screens\":[{\"id\":\"b\",\"statusbar_visible\":true,\"navigation_visible\":false},{\"id\":\"a\",\"navigation_visible\":false}]}" );
 z3_chrome_flags f;assert(!z3_chrome_validate(yyjson_doc_get_root(d)));assert(!z3_chrome_for_screen(yyjson_doc_get_root(d),"a",&f)&&f.status&&f.nav);
 assert(!z3_chrome_for_screen(yyjson_doc_get_root(d),"b",&f)&&!f.status&&f.nav);
 yyjson_mut_doc *copy=NULL;assert(!z3_chrome_preserve(d,old,&copy)&&copy);size_t len;char *json=yyjson_mut_write(copy,0,&len);assert(json);yyjson_doc *merged=yyjson_read(json,len,0);assert(merged);
 assert(!z3_chrome_for_screen(yyjson_doc_get_root(merged),"a",&f)&&f.status&&!f.nav);assert(!z3_chrome_for_screen(yyjson_doc_get_root(merged),"b",&f)&&!f.status&&f.nav);
 free(json);yyjson_doc_free(merged);yyjson_mut_doc_free(copy);yyjson_doc_free(d);yyjson_doc_free(old);
 const char *bad[]={"{\"screens\":[{\"statusbar_visible\":1}]}","{\"screens\":[{\"navigation_visible\":null}]}","{\"screens\":[{\"statusbar_visible\":true,\"statusbar_visible\":false}]}","{\"screens\":[],\"screens\":[{}]}"};
 for(unsigned i=0;i<sizeof bad/sizeof *bad;i++){d=parse(bad[i]);assert(z3_chrome_validate(yyjson_doc_get_root(d))==Z3_INVALID);yyjson_doc_free(d);}
 d=parse("{\"screens\":[{\"id\":\"a\"},{\"id\":\"b\",\"content_region\":null}]}");
 old=parse("{\"screens\":[{\"id\":\"a\",\"content_region\":{\"package\":\"my-region\",\"component\":\"example.content\"}},{\"id\":\"b\",\"content_region\":{\"package\":\"my-region\",\"component\":\"example.content\"}}]}");
 copy=NULL;assert(!z3_chrome_preserve(d,old,&copy)&&copy);json=yyjson_mut_write(copy,0,&len);assert(json);merged=yyjson_read(json,len,0);assert(merged);
 z3_content_region_spec spec;assert(!z3_content_region_for_screen(yyjson_doc_get_root(merged),"a",&spec)&&!strcmp(spec.package,"my-region")&&!strcmp(spec.component,"example.content"));
 assert(!z3_content_region_for_screen(yyjson_doc_get_root(merged),"b",&spec)&&!spec.package[0]);
 free(json);yyjson_doc_free(merged);yyjson_mut_doc_free(copy);yyjson_doc_free(d);yyjson_doc_free(old);
 const char *bad_region[]={"{\"screens\":[{\"content_region\":true}]}","{\"screens\":[{\"content_region\":{\"package\":\"../bad\",\"component\":\"ok\"}}]}","{\"screens\":[{\"content_region\":{\"package\":\"valid\",\"component\":\"x/y\"}}]}","{\"screens\":[{\"content_region\":{\"package\":\"valid\",\"package\":\"dup\"}}]}","{\"screens\":[{\"content_region\":null,\"content_region\":null}]}"};
 for(size_t i=0;i<sizeof bad_region/sizeof *bad_region;i++){d=parse(bad_region[i]);assert(z3_chrome_validate(yyjson_doc_get_root(d))==Z3_INVALID);yyjson_doc_free(d);}
 puts("PASS content region parsing, legacy editor preservation, null clear, invalid identifiers and duplicate fields");
 puts("PASS original geometry, both strip orders, per-screen flags, ID-based preservation, invalid JSON rejection");return 0;
}

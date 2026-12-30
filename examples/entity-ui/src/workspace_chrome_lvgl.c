#include "workspace_chrome_lvgl.h"
static z3_rect rect(lv_obj_t *o){return (z3_rect){lv_obj_get_x(o),lv_obj_get_y(o),lv_obj_get_width(o),lv_obj_get_height(o)};}
static void place(lv_obj_t *o,z3_rect r,bool enabled){
 lv_obj_set_pos(o,r.x,r.y);lv_obj_set_size(o,r.width,r.height);lv_obj_set_hidden(o,!enabled);
}
int z3_chrome_view_init(z3_chrome_view *v,lv_obj_t *status,lv_obj_t *nav,lv_obj_t *content){
 if(!v)return Z3_INVALID;
 *v=(z3_chrome_view){.current={true,true}};
 if(!status||!nav||!content||status==nav||nav==content||status==content)return Z3_UNSUPPORTED;
 lv_obj_t *p=lv_obj_get_parent(content);if(!p||lv_obj_get_parent(nav)!=p||lv_obj_get_parent(status)!=p)return Z3_UNSUPPORTED;
 lv_obj_update_layout(p);
 if(lv_obj_get_style_layout(p,0)!=LV_LAYOUT_NONE||lv_obj_get_style_pad_left(p,0)||lv_obj_get_style_pad_top(p,0)||lv_obj_get_style_pad_right(p,0)||lv_obj_get_style_pad_bottom(p,0)||lv_obj_get_style_border_width(p,0))return Z3_UNSUPPORTED;
 if(lv_obj_is_hidden(status)||lv_obj_is_hidden(nav)||lv_obj_is_hidden(content))return Z3_UNSUPPORTED;
 z3_chrome_geometry g={{0,0,lv_obj_get_content_width(p),lv_obj_get_content_height(p)},rect(status),rect(nav),rect(content)},test;
 if(z3_chrome_plan(&g,(z3_chrome_flags){false,false},&test)||z3_chrome_plan(&g,(z3_chrome_flags){true,false},&test)||z3_chrome_plan(&g,(z3_chrome_flags){false,true},&test))return Z3_UNSUPPORTED;
 *v=(z3_chrome_view){p,status,nav,content,g,{true,true},true,0};return Z3_OK;
}
int z3_chrome_view_apply(z3_chrome_view *v,z3_chrome_flags f){
 return z3_chrome_view_apply_sized(v,f,0);
}
int z3_chrome_view_apply_sized(z3_chrome_view *v,z3_chrome_flags f,int height){
 if(!v)return Z3_INVALID;
 if(f.status==v->current.status&&f.nav==v->current.nav&&height==v->status_height)return Z3_OK;
 if(!v->ready)return Z3_UNSUPPORTED;
 if(lv_obj_get_content_width(v->parent)!=v->baseline.bounds.width||lv_obj_get_content_height(v->parent)!=v->baseline.bounds.height)return Z3_UNSUPPORTED;
 z3_chrome_geometry g;int rc=z3_chrome_plan_sized(&v->baseline,f,height,&g);if(rc)return rc;
 place(v->status,g.status,f.status);place(v->nav,g.nav,f.nav);place(v->content,g.content,true);
 lv_obj_update_layout(v->parent);v->current=f;v->status_height=height;return Z3_OK;
}

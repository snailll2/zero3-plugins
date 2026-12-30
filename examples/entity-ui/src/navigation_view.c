#include "navigation_view.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
 z3_navigation nav;
} nav_instance;
struct z3_navigation_view {
 z3_region_registry *registry;
 z3_region_factory factory;
 z3_workspace_view *view;
 lv_obj_t *rail,*stage;
 nav_instance *instance;
 /* Borrowed only for the synchronous factory create call. */
 const z3_navigation *source;
 const z3_layout_config_t *cfg;
 int active;
};
static int create(void *context,void *parent,const z3_region_placement *p,void **out){
 z3_navigation_view *v=context;
 nav_instance *i=calloc(1,sizeof *i);if(!i)return Z3_FAILED;
 i->nav=*v->source;
 lv_obj_t *o=lv_obj_create(parent);if(!o){free(i);return Z3_FAILED;}
 lv_obj_remove_style_all(o);lv_obj_set_pos(o,p->rect.x,p->rect.y);
 lv_obj_set_size(o,LV_PCT(100),LV_PCT(100));
 lv_obj_set_scrollable(o,true);lv_obj_set_scroll_dir(o,LV_DIR_VER);lv_obj_set_scrollbar_mode(o,LV_SCROLLBAR_MODE_OFF);
 i->nav.rail=o;
 z3_navigation_render(&i->nav,v->cfg,v->active);
 v->instance=i;*out=i;return Z3_OK;
}
static void destroy(void *context,void *instance){
 z3_navigation_view *v=context;nav_instance *i=instance;
 if(v->instance==i)v->instance=NULL;
 lv_obj_t *o=i->nav.rail;z3_navigation_destroy(&i->nav);lv_obj_delete(o);free(i);
}
void z3_navigation_view_destroy(z3_navigation_view **handle){
 if(!handle||!*handle)return;
 z3_navigation_view *v=*handle;*handle=NULL;
 z3_workspace_unmount(&v->view);
 if(v->stage)lv_obj_delete(v->stage);
 if(v->registry){(void)z3_regions_unregister(v->registry,&v->factory);(void)z3_regions_destroy(v->registry);}
 free(v);
}
int z3_navigation_view_render(z3_navigation_view **handle,const z3_navigation *src,const z3_layout_config_t *cfg,int active){
 if(!handle||!src||!src->rail||!cfg||cfg->screen_count<1||cfg->screen_count>Z3_MAX_SCREENS||active<0||active>=cfg->screen_count)return Z3_INVALID;
 if(*handle&&(*handle)->rail!=src->rail)return Z3_CONFLICT;
 lv_obj_update_layout(src->rail);
 z3_rect bounds={0,0,lv_obj_get_content_width(src->rail),lv_obj_get_content_height(src->rail)};
 if(bounds.width<1||bounds.height<1)return Z3_UNSUPPORTED;
 z3_navigation_view *v=calloc(1,sizeof *v);if(!v)return Z3_FAILED;
 v->rail=src->rail;v->source=src;v->cfg=cfg;v->active=active;
 v->registry=z3_regions_create();if(!v->registry){free(v);return Z3_FAILED;}
 v->factory=(z3_region_factory){Z3_WORKSPACE_API_VERSION,"navigation.default",v,create,destroy};
 int rc=z3_regions_register(v->registry,&v->factory);
 if(!rc){
  v->stage=lv_obj_create(v->rail);
  if(!v->stage)rc=Z3_FAILED;
 }
 if(!rc){
  lv_obj_remove_style_all(v->stage);lv_obj_set_pos(v->stage,0,0);
  lv_obj_set_size(v->stage,LV_PCT(100),LV_PCT(100));lv_obj_set_scrollable(v->stage,false);
  lv_obj_set_hidden(v->stage,true);lv_obj_set_ignore_layout(v->stage,true);
  z3_region_spec spec={"navigation","navigation.default",Z3_REGION_FILL,true,0};
  rc=z3_workspace_mount(v->registry,&spec,1,&bounds,1,1,v->stage,&v->view);
 }
 v->source=NULL;v->cfg=NULL;
 if(rc){z3_navigation_view_destroy(&v);return rc;}
 if(*handle)z3_navigation_view_destroy(handle);
 else {
  /* Remove the original Editor placeholder children only after success. */
  for(uint32_t n=lv_obj_get_child_count(v->rail);n>0;n--){lv_obj_t *child=lv_obj_get_child(v->rail,(int32_t)n-1);if(child!=v->stage)lv_obj_delete(child);}
 }
 lv_obj_set_hidden(v->stage,false);*handle=v;return Z3_OK;
}
void z3_navigation_view_localize(z3_navigation_view *v){if(v&&v->instance)z3_navigation_localize(&v->instance->nav);}

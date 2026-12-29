#ifndef Z3_CONTENT_SUBNAV_H
#define Z3_CONTENT_SUBNAV_H
#include "lvgl.h"
#include "z3/workspace_router.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct z3_content_subnav z3_content_subnav;
typedef int (*z3_content_subnav_select_fn)(void *context, const char *route_id);
typedef struct {
    const z3_workspace_route *routes;
    size_t count;
    const char *active_route;
    z3_content_subnav_select_fn select;
    void *context;
    const lv_font_t *font;
    uint32_t accent, surface, text, muted;
    unsigned height;
} z3_content_subnav_config;

/* Creates a horizontal second-level menu inside the Content Region. It only
 * emits route IDs; it never accesses or mounts the page provider. */
int z3_content_subnav_create(lv_obj_t *parent,
                            const z3_content_subnav_config *config,
                            z3_content_subnav **out);
int z3_content_subnav_set_active(z3_content_subnav *view,
                                 const char *route_id);
lv_obj_t *z3_content_subnav_root(const z3_content_subnav *view);
void z3_content_subnav_destroy(z3_content_subnav **view);

#ifdef __cplusplus
}
#endif
#endif

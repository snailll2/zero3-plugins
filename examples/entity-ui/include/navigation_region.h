#ifndef Z3_NAVIGATION_REGION_H
#define Z3_NAVIGATION_REGION_H
#include "lvgl.h"
#include "z3/i18n.h"
#include "z3_layout_config.h"
#include <stdbool.h>
/* Borrowed Editor rail, UI owner only. Render owns its children, not the rail.
 * Callback context and fonts must outlive the component. Destroy before parent. */
typedef struct {
 lv_obj_t *rail; z3_i18n *i18n; bool locale_in_settings;
 const lv_font_t *font12,*font14;
 void *context;
 int (*show)(void *,const char *);
 int (*set_locale)(void *,const char *);
 void (*open_settings)(void *),(*open_plugins)(void *);
} z3_navigation;
void z3_navigation_render(z3_navigation *,const z3_layout_config_t *,int active);
void z3_navigation_localize(z3_navigation *);
void z3_navigation_destroy(z3_navigation *);
#endif

#ifndef Z3_NAVIGATION_VIEW_H
#define Z3_NAVIGATION_VIEW_H
#include "navigation_region.h"
#include "z3/workspace.h"
/* Built-in Region Factory; the Editor rail remains a borrowed geometry slot.
 * All methods are UI-owner only. Callback context and fonts outlive the view. */
typedef struct z3_navigation_view z3_navigation_view;
int z3_navigation_view_render(z3_navigation_view **,const z3_navigation *,const z3_layout_config_t *,int active);
void z3_navigation_view_localize(z3_navigation_view *);
void z3_navigation_view_destroy(z3_navigation_view **);
#endif

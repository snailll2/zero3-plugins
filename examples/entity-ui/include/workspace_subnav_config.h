#ifndef Z3_WORKSPACE_SUBNAV_CONFIG_H
#define Z3_WORKSPACE_SUBNAV_CONFIG_H
#include "yyjson.h"
#include "z3/types.h"
/* Validates the additive per-screen Content Subnav child-route extension.
 * Z3_OK for legacy layouts without subnav; malformed or unsupported layouts
 * are rejected before they are persisted or mounted. */
int z3_workspace_subnav_validate_root(yyjson_val *root);

/* A62: screen-local menu model; no Workspace Router registration. The route
 * record is reused as a view-data ABI only. IDs retain the A59 stable prefix
 * for compatibility with the existing LVGL menu and Page Provider lookup. */
#include "z3/workspace_router.h"
#define Z3_CONTENT_MENU_MAX 12u
typedef struct {
 z3_workspace_route items[Z3_CONTENT_MENU_MAX];
 size_t count;
 size_t selected; /* SIZE_MAX if the screen has no visible enabled item */
} z3_content_menu;
int z3_content_menu_build(yyjson_val *screen,const char *root_id,
                          const char *preferred,bool strict,z3_content_menu *out);
/* Returns the selected menu's items (borrowed from screen). */
yyjson_val *z3_content_menu_items(yyjson_val *screen);
/* Heap-owned transient legacy layout, free() by caller. */
int z3_content_page_project(yyjson_val *root,size_t screen_index,const char *page_id,char **out,size_t *len);
#endif

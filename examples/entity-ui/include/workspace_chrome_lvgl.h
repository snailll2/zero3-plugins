#ifndef Z3_WORKSPACE_CHROME_LVGL_H
#define Z3_WORKSPACE_CHROME_LVGL_H
#include "workspace_chrome.h"
#include "lvgl.h"
typedef struct {lv_obj_t *parent,*status,*nav,*content;z3_chrome_geometry baseline;z3_chrome_flags current;bool ready;int status_height;} z3_chrome_view;
/* Borrow original named Editor slots, no replacement objects or ownership.
 * Only sibling slots under an absolute-layout parent are supported. */
int z3_chrome_view_init(z3_chrome_view *,lv_obj_t *status,lv_obj_t *nav,lv_obj_t *content);
int z3_chrome_view_apply(z3_chrome_view *,z3_chrome_flags);
int z3_chrome_view_apply_sized(z3_chrome_view *,z3_chrome_flags,int height);
#endif

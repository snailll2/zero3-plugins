#ifndef Z3_EDITOR_HOST_H
#define Z3_EDITOR_HOST_H
#include "lvgl.h"
#ifdef __cplusplus
extern "C" {
#endif
/* The Editor owns screen and named slots. Runtime only owns their children. */
typedef struct {
    lv_obj_t *screen;
    lv_obj_t *rail;
    lv_obj_t *cards;
    lv_obj_t *status_bar;
    lv_obj_t *card_prototype;
} z3_editor_host_t;

/* LVGL thread only. Returns -1 for missing/invalid Editor slots. */
int z3_editor_host_resolve(lv_obj_t *editor_screen, z3_editor_host_t *out);
#ifdef __cplusplus
}
#endif
#endif

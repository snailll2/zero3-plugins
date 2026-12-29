#ifndef Z3_THEME_EDITOR_H
#define Z3_THEME_EDITOR_H
#include "z3_theme_palette.h"
#include "lvgl.h"
/* LVGL UI thread only. Mutate the permanently attached Editor styles, never
 * delete/rebuild generated screens; styles are shared and remain valid. */
void z3_theme_apply_editor_styles(const z3_theme_palette_t *theme);
/* Correct image-backed dropdown indicators and popup selection parts. */
void z3_theme_apply_control_parts(lv_obj_t *root);
#endif

#include <stdio.h>
#include <stdlib.h>
int tvg_engine_init(int engine, unsigned threads){(void)engine;(void)threads;fputs("TEST ONLY: ThorVG init bypass; vector draws forbidden\n",stderr);return 0;}
int tvg_engine_term(int engine){(void)engine;return 0;}
void tvg_canvas_destroy(void){fputs("FORBIDDEN VECTOR CALL: tvg_canvas_destroy\n",stderr);abort();}
void tvg_canvas_draw(void){fputs("FORBIDDEN VECTOR CALL: tvg_canvas_draw\n",stderr);abort();}
void tvg_canvas_push(void){fputs("FORBIDDEN VECTOR CALL: tvg_canvas_push\n",stderr);abort();}
void tvg_canvas_set_viewport(void){fputs("FORBIDDEN VECTOR CALL: tvg_canvas_set_viewport\n",stderr);abort();}
void tvg_canvas_sync(void){fputs("FORBIDDEN VECTOR CALL: tvg_canvas_sync\n",stderr);abort();}
void tvg_gradient_set_color_stops(void){fputs("FORBIDDEN VECTOR CALL: tvg_gradient_set_color_stops\n",stderr);abort();}
void tvg_gradient_set_spread(void){fputs("FORBIDDEN VECTOR CALL: tvg_gradient_set_spread\n",stderr);abort();}
void tvg_gradient_set_transform(void){fputs("FORBIDDEN VECTOR CALL: tvg_gradient_set_transform\n",stderr);abort();}
void tvg_linear_gradient_new(void){fputs("FORBIDDEN VECTOR CALL: tvg_linear_gradient_new\n",stderr);abort();}
void tvg_linear_gradient_set(void){fputs("FORBIDDEN VECTOR CALL: tvg_linear_gradient_set\n",stderr);abort();}
void tvg_paint_duplicate(void){fputs("FORBIDDEN VECTOR CALL: tvg_paint_duplicate\n",stderr);abort();}
void tvg_paint_get_bounds(void){fputs("FORBIDDEN VECTOR CALL: tvg_paint_get_bounds\n",stderr);abort();}
void tvg_paint_set_blend_method(void){fputs("FORBIDDEN VECTOR CALL: tvg_paint_set_blend_method\n",stderr);abort();}
void tvg_paint_set_composite_method(void){fputs("FORBIDDEN VECTOR CALL: tvg_paint_set_composite_method\n",stderr);abort();}
void tvg_paint_set_opacity(void){fputs("FORBIDDEN VECTOR CALL: tvg_paint_set_opacity\n",stderr);abort();}
void tvg_paint_set_transform(void){fputs("FORBIDDEN VECTOR CALL: tvg_paint_set_transform\n",stderr);abort();}
void tvg_picture_load_raw(void){fputs("FORBIDDEN VECTOR CALL: tvg_picture_load_raw\n",stderr);abort();}
void tvg_picture_new(void){fputs("FORBIDDEN VECTOR CALL: tvg_picture_new\n",stderr);abort();}
void tvg_radial_gradient_new(void){fputs("FORBIDDEN VECTOR CALL: tvg_radial_gradient_new\n",stderr);abort();}
void tvg_radial_gradient_set(void){fputs("FORBIDDEN VECTOR CALL: tvg_radial_gradient_set\n",stderr);abort();}
void tvg_shape_append_rect(void){fputs("FORBIDDEN VECTOR CALL: tvg_shape_append_rect\n",stderr);abort();}
void tvg_shape_close(void){fputs("FORBIDDEN VECTOR CALL: tvg_shape_close\n",stderr);abort();}
void tvg_shape_cubic_to(void){fputs("FORBIDDEN VECTOR CALL: tvg_shape_cubic_to\n",stderr);abort();}
void tvg_shape_line_to(void){fputs("FORBIDDEN VECTOR CALL: tvg_shape_line_to\n",stderr);abort();}
void tvg_shape_move_to(void){fputs("FORBIDDEN VECTOR CALL: tvg_shape_move_to\n",stderr);abort();}
void tvg_shape_new(void){fputs("FORBIDDEN VECTOR CALL: tvg_shape_new\n",stderr);abort();}
void tvg_shape_set_fill_color(void){fputs("FORBIDDEN VECTOR CALL: tvg_shape_set_fill_color\n",stderr);abort();}
void tvg_shape_set_fill_rule(void){fputs("FORBIDDEN VECTOR CALL: tvg_shape_set_fill_rule\n",stderr);abort();}
void tvg_shape_set_linear_gradient(void){fputs("FORBIDDEN VECTOR CALL: tvg_shape_set_linear_gradient\n",stderr);abort();}
void tvg_shape_set_radial_gradient(void){fputs("FORBIDDEN VECTOR CALL: tvg_shape_set_radial_gradient\n",stderr);abort();}
void tvg_shape_set_stroke_cap(void){fputs("FORBIDDEN VECTOR CALL: tvg_shape_set_stroke_cap\n",stderr);abort();}
void tvg_shape_set_stroke_color(void){fputs("FORBIDDEN VECTOR CALL: tvg_shape_set_stroke_color\n",stderr);abort();}
void tvg_shape_set_stroke_dash(void){fputs("FORBIDDEN VECTOR CALL: tvg_shape_set_stroke_dash\n",stderr);abort();}
void tvg_shape_set_stroke_join(void){fputs("FORBIDDEN VECTOR CALL: tvg_shape_set_stroke_join\n",stderr);abort();}
void tvg_shape_set_stroke_linear_gradient(void){fputs("FORBIDDEN VECTOR CALL: tvg_shape_set_stroke_linear_gradient\n",stderr);abort();}
void tvg_shape_set_stroke_miterlimit(void){fputs("FORBIDDEN VECTOR CALL: tvg_shape_set_stroke_miterlimit\n",stderr);abort();}
void tvg_shape_set_stroke_radial_gradient(void){fputs("FORBIDDEN VECTOR CALL: tvg_shape_set_stroke_radial_gradient\n",stderr);abort();}
void tvg_shape_set_stroke_width(void){fputs("FORBIDDEN VECTOR CALL: tvg_shape_set_stroke_width\n",stderr);abort();}
void tvg_swcanvas_create(void){fputs("FORBIDDEN VECTOR CALL: tvg_swcanvas_create\n",stderr);abort();}
void tvg_swcanvas_set_target(void){fputs("FORBIDDEN VECTOR CALL: tvg_swcanvas_set_target\n",stderr);abort();}

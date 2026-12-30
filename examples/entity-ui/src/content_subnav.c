#include "content_subnav.h"
#include <stdlib.h>
#include <string.h>

struct z3_content_subnav {
    lv_obj_t *root;
    z3_content_subnav_select_fn select;
    void *context;
    uint32_t accent, surface, text, muted;
    char active[Z3_ID_SIZE];
};

static void apply_button(z3_content_subnav *v, lv_obj_t *button, bool active) {
    lv_obj_t *label = lv_obj_get_child(button, 0);
    lv_obj_set_style_bg_color(button,
        lv_color_hex(active ? v->accent : v->surface), 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(button, active ? 0 : 1, 0);
    lv_obj_set_style_border_color(button, lv_color_hex(v->muted), 0);
    lv_obj_set_style_radius(button, 10, 0);
    if (label) lv_obj_set_style_text_color(label,
        lv_color_hex(active ? 0xffffff : v->text), 0);
}

static void clicked(lv_event_t *event) {
    z3_content_subnav *v = lv_event_get_user_data(event);
    lv_obj_t *button = lv_event_get_target(event);
    const char *id = lv_obj_get_name(button);
    if (v && id && *id && v->select) (void)v->select(v->context, id);
}

int z3_content_subnav_create(lv_obj_t *parent,
                             const z3_content_subnav_config *c,
                             z3_content_subnav **out) {
    if (!out || *out || !parent || !c || !c->routes || !c->count ||
        c->count > Z3_WORKSPACE_MAX_ROUTES || !c->select ||
        !c->active_route || !c->active_route[0]) return Z3_INVALID;
    z3_content_subnav *v = calloc(1, sizeof *v);
    if (!v) return Z3_FAILED;
    v->select = c->select; v->context = c->context;
    v->accent = c->accent; v->surface = c->surface;
    v->text = c->text; v->muted = c->muted;
    if (strlen(c->active_route) >= sizeof v->active) { free(v); return Z3_LIMIT; }
    strcpy(v->active, c->active_route);
    v->root = lv_obj_create(parent);
    if (!v->root) { free(v); return Z3_FAILED; }
    lv_obj_set_name(v->root, "zero3_content_subnav");
    lv_obj_remove_style_all(v->root);
    lv_obj_set_width(v->root, LV_PCT(100));
    lv_obj_set_height(v->root, c->height ? (int32_t)c->height : 48);
    lv_obj_set_scrollable(v->root, true);
    lv_obj_set_scroll_dir(v->root, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(v->root, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_flex_flow(v->root, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(v->root, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(v->root, 4, 0);
    lv_obj_set_style_pad_column(v->root, 8, 0);
    lv_obj_set_style_bg_opa(v->root, LV_OPA_TRANSP, 0);
    bool active_found = false;
    for (size_t i = 0; i < c->count; ++i) {
        const z3_workspace_route *route = &c->routes[i];
        if ((route->kind != Z3_ROUTE_FILTER && route->kind != Z3_ROUTE_PROVIDER && route->kind != Z3_ROUTE_PAGE) || !route->id[0] ||
            !route->title[0] || !memchr(route->id, 0, sizeof route->id) ||
            !memchr(route->title, 0, sizeof route->title)) {
            z3_content_subnav_destroy(&v); return Z3_INVALID;
        }
        lv_obj_t *button = lv_button_create(v->root);
        if (!button) { z3_content_subnav_destroy(&v); return Z3_FAILED; }
        lv_obj_set_name(button, route->id);
        lv_obj_set_size(button, LV_SIZE_CONTENT, 36);
        lv_obj_set_style_min_width(button, 72, 0);
        lv_obj_set_style_pad_hor(button, 12, 0);
        lv_obj_set_style_shadow_width(button, 0, 0);
        lv_obj_t *label = lv_label_create(button);
        if (!label) { z3_content_subnav_destroy(&v); return Z3_FAILED; }
        if (c->font) lv_obj_set_style_text_font(label, c->font, 0);
        lv_label_set_text(label, route->title);
        lv_obj_center(label);
        bool active = !strcmp(route->id, v->active);
        active_found |= active;
        apply_button(v, button, active);
        lv_obj_add_event_cb(button, clicked, LV_EVENT_CLICKED, v);
    }
    if (!active_found) { z3_content_subnav_destroy(&v); return Z3_NOT_FOUND; }
    *out = v;
    return Z3_OK;
}

int z3_content_subnav_set_active(z3_content_subnav *v, const char *id) {
    if (!v || !v->root || !id || !*id) return Z3_INVALID;
    lv_obj_t *selected = lv_obj_find_by_name(v->root, id);
    if (!selected) return Z3_NOT_FOUND;
    for (uint32_t i = 0; i < lv_obj_get_child_count(v->root); ++i) {
        lv_obj_t *button = lv_obj_get_child(v->root, (int32_t)i);
        const char *name = lv_obj_get_name(button);
        apply_button(v, button, name && !strcmp(name, id));
    }
    if (strlen(id) >= sizeof v->active) return Z3_LIMIT;
    strcpy(v->active, id);
    return Z3_OK;
}

lv_obj_t *z3_content_subnav_root(const z3_content_subnav *v) {
    return v ? v->root : NULL;
}

void z3_content_subnav_destroy(z3_content_subnav **handle) {
    if (!handle || !*handle) return;
    z3_content_subnav *v = *handle;
    *handle = NULL;
    if (v->root) lv_obj_delete(v->root);
    free(v);
}

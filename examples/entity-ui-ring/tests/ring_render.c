/* Host-only smoke test: mounts every ring factory through the REAL widget
 * registry (framework/ui/src/widget.c) with a mock binding, feeds synthetic
 * z3_resource snapshots, renders on a real LVGL framebuffer and captures
 * PPM frames. Not a visual acceptance test — that happens on the panel. */
#include "z3/ui_factory_plugin.h"
#include "z3/widget_factory.h"
#include "z3/resource.h"
#include <lvgl.h>

#include <assert.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FRAME_W 480
#define FRAME_H 480
static unsigned char frame[FRAME_W * FRAME_H * 4];
static unsigned char rgb[FRAME_W * FRAME_H * 3];
static unsigned flushes;
static const char *capture_dir;

static void flush_ready(lv_display_t *display, const lv_area_t *area, uint8_t *pixels)
{
    assert(area->x1 == 0 && area->y1 == 0);
    assert(area->x2 == FRAME_W - 1 && area->y2 == FRAME_H - 1);
    for (unsigned i = 0; i < FRAME_W * FRAME_H; i++) {
        rgb[3 * i] = pixels[4 * i + 2];
        rgb[3 * i + 1] = pixels[4 * i + 1];
        rgb[3 * i + 2] = pixels[4 * i];
    }
    ++flushes;
    lv_display_flush_ready(display);
}

static void capture(lv_display_t *display, const char *name)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s.ppm", capture_dir, name);
    unsigned before = flushes;
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(display);
    assert(flushes > before);
    FILE *f = fopen(path, "wb");
    assert(f);
    fprintf(f, "P6\n%u %u\n255\n", FRAME_W, FRAME_H);
    assert(fwrite(rgb, 3, FRAME_W * FRAME_H, f) == FRAME_W * FRAME_H);
    assert(!fclose(f));
    printf("captured %s\n", name);
}

/* ---- mock binding ---------------------------------------------------------- */

static char last_invoke[2][96];
static unsigned invoke_count;
static char last_detail[64];
static z3_resource current;

static void set_str(z3_resource *r, const char *key, const char *value)
{
    z3_field *f = &r->fields[r->field_count++];
    snprintf(f->key, sizeof f->key, "%s", key);
    f->value.kind = Z3_V_STRING;
    snprintf(f->value.as.text, sizeof f->value.as.text, "%s", value);
}
static void set_num(z3_resource *r, const char *key, double value)
{
    z3_field *f = &r->fields[r->field_count++];
    snprintf(f->key, sizeof f->key, "%s", key);
    f->value.kind = Z3_V_REAL;
    f->value.as.real = value;
}
static void set_bool(z3_resource *r, const char *key, bool value)
{
    z3_field *f = &r->fields[r->field_count++];
    snprintf(f->key, sizeof f->key, "%s", key);
    f->value.kind = Z3_V_BOOL;
    f->value.as.b = value;
}
static void add_action(z3_resource *r, const char *name, z3_value_kind kind,
                       bool ranged, double min, double max)
{
    z3_action_spec *a = &r->actions[r->action_count++];
    snprintf(a->name, sizeof a->name, "%s", name);
    a->argument = kind;
    a->has_range = ranged;
    a->min = min;
    a->max = max;
}
static void base_resource(z3_resource *r, const char *type, const char *state,
                          z3_quality quality)
{
    memset(r, 0, sizeof *r);
    snprintf(r->id, sizeof r->id, "test.%s", type);
    snprintf(r->type, sizeof r->type, "%s", type);
    snprintf(r->name, sizeof r->name, "测试%s", type);
    snprintf(r->owner, sizeof r->owner, "mijia");
    r->quality = quality;
    r->revision = 7;
    set_str(r, "state_text", state);
    set_str(r, "unit", "°C");
}

static int mock_snapshot(void *context, const char *id, z3_resource *out)
{
    (void)context;
    (void)id;
    *out = current;
    return Z3_OK;
}
static int mock_invoke(void *context, const char *id, const char *action,
                       const z3_value *value, uint64_t *task)
{
    (void)context;
    (void)id;
    (void)value;
    snprintf(last_invoke[invoke_count % 2], sizeof last_invoke[0], "%s", action);
    ++invoke_count;
    *task = 1;
    return Z3_OK;
}
static int mock_invoke_at(void *context, const char *id, const char *action,
                          const z3_value *value, uint64_t expected, uint64_t *task)
{
    (void)expected;
    return mock_invoke(context, id, action, value, task);
}
static const void *mock_font(void *context, z3_widget_font_role role, unsigned px)
{
    (void)context;
    (void)role;
    (void)px;
    return &lv_font_montserrat_14;
}
static const void *mock_icon(void *context, const char *semantic_id, bool active)
{
    (void)context;
    (void)semantic_id;
    (void)active;
    return NULL; /* no icon artwork in the smoke fixture; icon stays hidden */
}
static void mock_detail(void *context, const char *entity_id)
{
    (void)context;
    snprintf(last_detail, sizeof last_detail, "%s", entity_id);
}

static lv_obj_t *find_label_with_text(lv_obj_t *root, const char *text)
{
    unsigned n = lv_obj_get_child_count(root);
    for (unsigned i = 0; i < n; i++) {
        lv_obj_t *child = lv_obj_get_child(root, i);
        if (lv_obj_check_type(child, &lv_label_class) &&
            !strcmp(lv_label_get_text(child), text))
            return child;
    }
    for (unsigned i = 0; i < n; i++) {
        lv_obj_t *found = find_label_with_text(lv_obj_get_child(root, i), text);
        if (found) return found;
    }
    return NULL;
}

static lv_obj_t *find_slider(lv_obj_t *root)
{
    unsigned n = lv_obj_get_child_count(root);
    for (unsigned i = 0; i < n; i++) {
        lv_obj_t *child = lv_obj_get_child(root, i);
        if (lv_obj_check_type(child, &lv_slider_class)) return child;
    }
    for (unsigned i = 0; i < n; i++) {
        lv_obj_t *found = find_slider(lv_obj_get_child(root, i));
        if (found) return found;
    }
    return NULL;
}

static lv_obj_t *find_button_named(lv_obj_t *root, const char *name)
{
    unsigned n = lv_obj_get_child_count(root);
    for (unsigned i = 0; i < n; i++) {
        lv_obj_t *child = lv_obj_get_child(root, i);
        const char *child_name = lv_obj_get_name(child);
        if (child_name && !strcmp(child_name, name)) return child;
    }
    for (unsigned i = 0; i < n; i++) {
        lv_obj_t *found = find_button_named(lv_obj_get_child(root, i), name);
        if (found) return found;
    }
    return NULL;
}

/* Synthetic pointer indev: press at the widget root's center, then release. */
static lv_obj_t *tap_target;
static unsigned tap_done, tap_phase;
static void tap_read_cb(lv_indev_t *indev, lv_indev_data_t *data)
{
    (void)indev;
    if (!tap_target) { data->state = LV_INDEV_STATE_RELEASED; tap_done = 1; return; }
    lv_area_t a;
    lv_obj_get_coords(tap_target, &a);
    data->point.x = lv_area_get_width(&a) / 2;
    data->point.y = lv_area_get_height(&a) / 2;
    if (tap_phase == 0) {
        data->state = LV_INDEV_STATE_PRESSED;
        tap_phase = 1;
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
        tap_done = 1;
    }
}

static lv_display_t *setup_display(void)
{
    lv_init();
    lv_display_t *display = lv_display_create(FRAME_W, FRAME_H);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_XRGB8888);
    lv_display_set_flush_cb(display, flush_ready);
    lv_display_set_buffers(display, frame, NULL, sizeof frame, LV_DISPLAY_RENDER_MODE_FULL);
    lv_obj_set_style_bg_color(lv_screen_active(), lv_color_hex(0x101418), 0);
    return display;
}

typedef struct {
    const char *component;
    const char *file;
    int w, h;
} shot;

int main(int argc, char **argv)
{
    assert(argc == 3);
    const char *module_path = argv[1];
    capture_dir = argv[2];

    void *library = dlopen(module_path, RTLD_NOW);
    if (!library) {
        fprintf(stderr, "dlopen failed: %s\n", dlerror());
        return 2;
    }
    const z3_ui_factory_plugin *(*entry)(void);
    int (*metadata_fn)(uint32_t, z3_widget_metadata *);
    *(void **)(&entry) = dlsym(library, "z3_ui_factory_entry");
    *(void **)(&metadata_fn) = dlsym(library, "z3_ui_factory_metadata");
    assert(entry != NULL);
    assert(metadata_fn != NULL);
    const z3_ui_factory_plugin *plugin = entry();
    assert(plugin != NULL);
    assert(plugin->abi == Z3_UI_FACTORY_PLUGIN_ABI);
    assert(!strcmp(plugin->id, "entity-ui-ring"));
    assert(!strcmp(plugin->required_host_abi, "zero3-freelayout-host-v1"));
    assert(plugin->factory_count == 8);
    const z3_widget_factory *first = plugin->factory_at(0);
    assert(first && !strcmp(first->component_id, "ring.switch"));
    assert(!strcmp(first->renderer_id, "lvgl9"));
    assert(!strcmp(first->resource_type, "switch"));

    z3_widget_metadata meta;
    assert(metadata_fn(5, &meta) == Z3_OK);
    assert(!strcmp(meta.title, "空调"));
    assert(meta.mount_kind == Z3_WIDGET_MOUNT_NATIVE);
    assert(meta.regions == Z3_WIDGET_REGION_CONTENT);
    printf("descriptor + metadata contract: PASS\n");

    lv_display_t *display = setup_display();

    z3_widget_registry *registry = z3_widgets_create(16);
    assert(registry);
    z3_widget_visuals visuals = {NULL, mock_font, mock_icon, mock_detail};
    assert(z3_widgets_set_visuals(registry, &visuals) == Z3_OK);

    /* Mirror ui_factory_module.c: scoped registration + editor metadata per
     * factory, so mount_package_ex resolves components by package. */
    for (uint32_t i = 0; i < plugin->factory_count; i++) {
        assert(z3_widgets_register_scoped(registry, plugin->id, plugin->factory_at(i)) == Z3_OK);
        z3_widget_metadata factory_meta;
        memset(&factory_meta, 0, sizeof factory_meta);
        int mrc = metadata_fn(i, &factory_meta);
        assert(mrc == Z3_OK);
        assert(z3_widgets_metadata_set(registry, i, &factory_meta) == Z3_OK);
    }

    z3_binding_api binding = {NULL, mock_snapshot, mock_invoke, mock_invoke_at};
    z3_theme theme = {0x1082, 0x1A2B, 0xE71C, 0x4DFB, 0x52CC};
    static const shot shots[] = {
        {"ring.switch", "switch_on_compact", 106, 106},
        {"ring.switch", "switch_off_compact", 106, 106},
        {"ring.light", "light_on_compact", 106, 106},
        {"ring.light", "light_on_rich", 224, 224},
        {"ring.sensor", "sensor_compact", 106, 106},
        {"ring.sensor", "sensor_rich", 224, 224},
        {"ring.binary_sensor", "binary_on_compact", 106, 106},
        {"ring.climate", "climate_rich", 224, 224},
        {"ring.climate", "climate_compact", 106, 106},
        {"ring.cover", "cover_rich", 224, 224},
        {"ring.fan", "fan_rich", 224, 224},
        {"ring.switch", "switch_unavailable", 106, 106},
    };
    for (size_t i = 0; i < sizeof shots / sizeof shots[0]; i++) {
        /* Build the synthetic snapshot for this case. */
        const char *domain = shots[i].component + strlen("ring.");
        if (!strcmp(domain, "switch") && strstr(shots[i].file, "unavailable")) {
            base_resource(&current, domain, "unavailable", Z3_UNAVAILABLE);
        } else if (!strcmp(domain, "switch")) {
            base_resource(&current, domain, strstr(shots[i].file, "_off") ? "off" : "on", Z3_VALID);
            add_action(&current, "set_power", Z3_V_BOOL, false, 0, 0);
            set_bool(&current, "power", !strstr(shots[i].file, "_off"));
        } else if (!strcmp(domain, "light")) {
            base_resource(&current, domain, "on", Z3_VALID);
            add_action(&current, "set_power", Z3_V_BOOL, false, 0, 0);
            set_bool(&current, "power", true);
            add_action(&current, "set_brightness", Z3_V_INT, true, 0, 255);
            set_num(&current, "brightness", 178);
        } else if (!strcmp(domain, "sensor")) {
            base_resource(&current, domain, "23.5", Z3_VALID);
            set_num(&current, "value", 23.5);
            set_str(&current, "unit", "°C");
        } else if (!strcmp(domain, "binary_sensor")) {
            base_resource(&current, domain, "on", Z3_VALID);
        } else if (!strcmp(domain, "climate")) {
            base_resource(&current, domain, "cool", Z3_VALID);
            add_action(&current, "set_power", Z3_V_BOOL, false, 0, 0);
            add_action(&current, "set_temperature", Z3_V_REAL, true, 16, 30);
            set_num(&current, "target_temperature", 24);
            set_num(&current, "current_temperature", 22.3);
            set_num(&current, "temperature_step", 0.5);
        } else if (!strcmp(domain, "cover")) {
            base_resource(&current, domain, "open", Z3_VALID);
            add_action(&current, "set_cover_position", Z3_V_INT, true, 0, 100);
            add_action(&current, "stop_cover", Z3_V_NULL, false, 0, 0);
            set_num(&current, "position", 40);
        } else if (!strcmp(domain, "fan")) {
            base_resource(&current, domain, "on", Z3_VALID);
            add_action(&current, "set_power", Z3_V_BOOL, false, 0, 0);
            add_action(&current, "set_fan_percent", Z3_V_INT, true, 0, 100);
            set_num(&current, "fan_percent", 60);
        }

        lv_obj_t *parent = lv_obj_create(lv_screen_active());
        lv_obj_remove_style_all(parent);
        lv_obj_set_pos(parent, 20, 20);
        lv_obj_set_size(parent, shots[i].w, shots[i].h);

        z3_widget *widget = NULL;
        int rc = z3_widget_mount_package_ex(registry, "entity-ui-ring",
                                            shots[i].component, "lvgl9",
                                            current.id, binding, parent,
                                            NULL, 0, &widget);
        if (rc) {
            fprintf(stderr, "mount %s failed: %d\n", shots[i].component, rc);
            return 3;
        }
        z3_rect rect = {0, 0, shots[i].w, shots[i].h};
        z3_widget_resize(widget, &rect);
        z3_widget_set_theme(widget, &theme);
        assert(z3_widget_refresh(widget) == Z3_OK);
        lv_refr_now(display);
        capture(display, shots[i].file);

        /* Contract probes on selected cases. */
        lv_obj_t *widget_root = lv_obj_get_child(parent, 0);
        assert(widget_root != NULL);
        unsigned base_invokes = invoke_count;
        if (!strcmp(shots[i].file, "switch_on_compact")) {
            lv_obj_send_event(widget_root, LV_EVENT_CLICKED, NULL);
            assert(invoke_count == base_invokes + 1 &&
                   !strcmp(last_invoke[(invoke_count - 1) % 2], "set_power"));
        }
        if (!strcmp(shots[i].file, "switch_unavailable")) {
            lv_obj_send_event(widget_root, LV_EVENT_CLICKED, NULL);
            assert(invoke_count == base_invokes); /* offline: no command sent */
            assert(!strcmp(last_detail, "test.switch"));
            assert(find_label_with_text(widget_root, "离线") != NULL);
            assert(find_label_with_text(widget_root, "--") != NULL);
        }
        if (!strcmp(shots[i].file, "light_on_rich")) {
            assert(find_slider(widget_root) != NULL);
        }
        if (!strcmp(shots[i].file, "cover_rich")) {
            lv_obj_t *open_btn = find_button_named(widget_root, "open");
            lv_obj_t *stop_btn = find_button_named(widget_root, "stop");
            assert(open_btn && stop_btn);
            lv_obj_send_event(open_btn, LV_EVENT_CLICKED, NULL);
            assert(invoke_count == base_invokes + 1 &&
                   !strcmp(last_invoke[(invoke_count - 1) % 2], "set_cover_position"));
            lv_obj_send_event(stop_btn, LV_EVENT_CLICKED, NULL);
            assert(invoke_count == base_invokes + 2 &&
                   !strcmp(last_invoke[(invoke_count - 1) % 2], "stop_cover"));
        }
        if (!strcmp(shots[i].file, "sensor_compact")) {
            lv_obj_send_event(widget_root, LV_EVENT_CLICKED, NULL);
            assert(!strcmp(last_detail, "test.sensor"));
            /* Real indev tap: route a synthetic press+release through LVGL's
             * input pipeline and require the widget root to receive CLICKED
             * (hit-test through non-clickable arc/center children). */
            tap_target = widget_root;
            tap_done = 0;
            lv_indev_t *indev = lv_indev_create();
            assert(indev);
            lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
            lv_indev_set_read_cb(indev, tap_read_cb);
            for (unsigned tick = 0; tick < 40 && !tap_done; tick++) {
                lv_timer_handler();
                lv_tick_inc(5);
            }
            lv_indev_delete(indev);
            assert(tap_done && "indev tap never produced CLICKED on the widget root");
            assert(!strcmp(last_detail, "test.sensor") && "indev tap did not reach on_root_click");
        }
        (void)z3_widget_unmount(widget);
        lv_obj_delete(parent);
        lv_refr_now(display);
    }

    assert(z3_widgets_destroy_checked(registry) == Z3_OK);
    dlclose(library);
    lv_display_delete(display);
    printf("entity-ui-ring smoke: PASS (%u frames)\n",
           (unsigned)(sizeof shots / sizeof shots[0]));
    return 0;
}

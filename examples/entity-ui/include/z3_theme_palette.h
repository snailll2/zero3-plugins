#ifndef Z3_THEME_PALETTE_H
#define Z3_THEME_PALETTE_H
/* ZERO3 2.1 multi-theme palette. No LVGL dependency: suitable for the HTML
 * designer's JSON export, host tests, and the device runtime. */
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
#define Z3_THEME_DOMAIN_LIMIT 32

typedef struct {
    char name[32];
    uint32_t rgb;
} z3_theme_domain_accent_t;

typedef struct {
    char id[48];
    char name[64];
    int dark;
    uint32_t background, card, surface, card_alt, border, ink, muted;
    uint32_t accent, accent_fg, active_tint, switch_off;
    uint32_t success, warning, error, offline;
    uint32_t control_bg, control_fg;
    uint8_t card_radius, control_radius, border_width, shadow_width;
    uint16_t duration_ms;
    uint8_t reduce_motion;
    uint8_t domain_count;
    z3_theme_domain_accent_t domain[Z3_THEME_DOMAIN_LIMIT];
} z3_theme_palette_t;

/* Supported names: light, dark, mint, warm — plus a resource-package theme
 * key installed by z3_theme_resource_install. Zero on success. */
int z3_theme_preset(const char *id, z3_theme_palette_t *out);
/* Atomic parse: invalid JSON/field leaves *out untouched. Accepts both the
 * richer editor format and the resource-package V1 descriptor ("base" +
 * "colors" with text/text_muted, "metrics.radius"). */
int z3_theme_parse_json(const char *json, size_t length,
                         z3_theme_palette_t *out, char *error, size_t error_size);
/* Resource-package themes (protocol 9). install parses the signed descriptor
 * and keeps the palette under the assets key; preset() then resolves that key.
 * install of an invalid descriptor clears any previous resource theme. */
int z3_theme_resource_install(const char *key, const char *json, size_t length,
                               char *error, size_t error_size);
void z3_theme_resource_reset(void);
const char *z3_theme_resource_key(void);
/* No more than 64 KiB; non-regular files and invalid JSON are rejected. */
int z3_theme_load_file(const char *path, z3_theme_palette_t *out,
                        char *error, size_t error_size);
int z3_theme_validate(const z3_theme_palette_t *t);
uint32_t z3_theme_domain_color(const z3_theme_palette_t *t,
                                const char *domain);
const z3_theme_palette_t *z3_theme_current(void);
void z3_theme_install(const z3_theme_palette_t *palette);
#ifdef __cplusplus
}
#endif
#endif

#ifndef Z3_RING_CARD_H
#define Z3_RING_CARD_H
#include "z3/widget_factory.h"
#include <stddef.h>
/* Ring-style entity card factories ("实体卡片 · 环形"). One LVGL renderer
 * serves all eight components; the descriptor table below is the single
 * source of truth shared by the module entry, the signed catalog and the
 * editor metadata. Everything renders through the public SDK widget contract:
 * host fonts/icons/theme via z3_widget_font/z3_widget_icon/z3_widget_set_theme,
 * actions via z3_widget_action, card taps via z3_widget_request_detail. */
typedef struct {
 const char *domain,*title,*icon,*category;
} ring_factory_decl;
#define Z3_RING_FACTORY_COUNT 8u
size_t z3_ring_factory_count(void);
const z3_widget_factory *z3_ring_factory_at(size_t ordinal);
int z3_ring_factory_metadata(size_t ordinal,z3_widget_metadata *out);
#endif

#ifndef Z3_FREE_CARD_ADAPTER_H
#define Z3_FREE_CARD_ADAPTER_H
#include "z3/widget_factory.h"
#include "z3/i18n.h"
#include "z3_free_card_lvgl.h"
/* Card factories follow the public z3_widget_factory contract: `parent` is an
 * lv_obj_t container and the per-instance JSON config carries domain,
 * entity_id, optional caption/icon/background_path and optional template JSON.
 * The adapter borrows host-provided fonts/icons/theme through SDK widget APIs. */
/* Additional domains may be read-only; supported does not imply full device parity. */
bool z3_card_supported(const char *domain);
int z3_cards_register(z3_widget_registry *registry);
enum { Z3_ENTITY_CARD_FACTORY_COUNT = 0
#define Z3_FREELAYOUT_FACTORY(n,t,i,c,k) + 1
#include "freelayout_factories.def"
#undef Z3_FREELAYOUT_FACTORY
};
/* Card factories plus the four status-strip region widgets. */
enum { Z3_FREELAYOUT_FACTORY_COUNT = Z3_ENTITY_CARD_FACTORY_COUNT + 4 };
/* Stable factory enumeration used by the signed dynamic UI module entry. */
size_t z3_cards_factory_count(void);
const z3_widget_factory *z3_cards_factory_at(size_t ordinal);
#endif

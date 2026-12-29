#include "free_card_adapter.h"
#include "z3/ui_factory_plugin.h"

static const z3_widget_factory *factory_at(uint32_t ordinal)
{
    return z3_cards_factory_at((size_t)ordinal);
}

static const z3_ui_factory_plugin descriptor = {
    .abi = Z3_UI_FACTORY_PLUGIN_ABI,
    .size = sizeof(z3_ui_factory_plugin),
    .id = "entity-ui",
    .required_host_abi = "zero3-freelayout-host-v1",
    .factory_count = Z3_FREELAYOUT_FACTORY_COUNT,
    .factory_at = factory_at
};

Z3_UI_FACTORY_EXPORT const z3_ui_factory_plugin *z3_ui_factory_entry(void)
{
    return &descriptor;
}

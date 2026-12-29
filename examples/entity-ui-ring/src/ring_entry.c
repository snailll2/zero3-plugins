#include "ring_card.h"
#include "z3/ui_factory_plugin.h"

/* Signed native module entry: same contract as entity-ui (host ABI
 * zero3-freelayout-host-v1). The package id must exactly match the signed
 * installed package; the host verifies it before dlopen and again at
 * registration (package-scoped, so component IDs stay unique per package). */
static const z3_widget_factory *factory_at(uint32_t ordinal)
{
    return z3_ring_factory_at((size_t)ordinal);
}

static int metadata_at(uint32_t ordinal, z3_widget_metadata *out)
{
    return z3_ring_factory_metadata((size_t)ordinal, out);
}

static const z3_ui_factory_plugin descriptor = {
    .abi = Z3_UI_FACTORY_PLUGIN_ABI,
    .size = sizeof(z3_ui_factory_plugin),
    .id = "entity-ui-ring",
    .required_host_abi = "zero3-freelayout-host-v1",
    .factory_count = Z3_RING_FACTORY_COUNT,
    .factory_at = factory_at,
};

Z3_UI_FACTORY_EXPORT const z3_ui_factory_plugin *z3_ui_factory_entry(void)
{
    return &descriptor;
}

Z3_UI_FACTORY_EXPORT int z3_ui_factory_metadata(uint32_t ordinal, z3_widget_metadata *out)
{
    return metadata_at(ordinal, out);
}

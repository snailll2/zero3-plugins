#include "freelayout_plugin.h"
#include <assert.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdint.h>

unsigned long long ic_flight_mono_ms(void) { return 0; }
void ic_flight_event(const char *fmt, ...)
{
    (void)fmt;
}

int main(void)
{
    z3_widget_registry *registry = z3_widgets_create(40);
    assert(registry != NULL);
    assert(z3_freelayout_plugin_register(registry) == Z3_OK);
    assert(z3_widgets_count(registry) == 25);
    z3_widgets_destroy(registry);
    puts("entity-ui plugin contract: PASS");
    return 0;
}

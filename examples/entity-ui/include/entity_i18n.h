#ifndef Z3_ENTITY_I18N_H
#define Z3_ENTITY_I18N_H
#include "z3/i18n.h"
/* Borrowed workspace i18n handle shared by entity-ui surfaces that the widget
 * factory contract does not reach (status-strip region widgets): they only get
 * an opaque z3_widget, so they translate through this handle with z3_tr. The
 * handle is process-lifetime and optional; z3_tr(NULL,...) returns the caller
 * fallback, which keeps today's built-in text when no workspace is mounted. */
z3_i18n *z3_entity_ui_i18n(void);
void z3_entity_ui_i18n_set(z3_i18n *i);
#endif

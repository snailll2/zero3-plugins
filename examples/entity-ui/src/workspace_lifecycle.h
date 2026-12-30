#ifndef Z3_WORKSPACE_LIFECYCLE_H
#define Z3_WORKSPACE_LIFECYCLE_H
#include <stdbool.h>
#include "z3/types.h"
#include "z3/resource.h"
/* Single UI-owner thread; no worker or LVGL callback may race this gate.
 * A failure after entering the gate is sticky until process restart and
 * external reconciliation. A successful release is not a process-wide proof. */
typedef enum { Z3_WS_RUNNING=0, Z3_WS_RELEASING, Z3_WS_QUIESCED,
 Z3_WS_RESTORING, Z3_WS_FAULTED } z3_ws_lifecycle_state;
typedef struct { z3_ws_lifecycle_state state; char package[32]; } z3_ws_lifecycle;
typedef struct {
 void *context;
 int (*prepare)(void *,const char *);
 int (*release)(void *);
 int (*restore)(void *);
} z3_ws_lifecycle_ops;
/* Release each owned reference once. Compact failures for later shutdown.
 * Caller has already destroyed all widgets; count now tracks watches only. */
int z3_ws_release_watches(char ids[][Z3_RESOURCE_ID_CAP],size_t *count,void *ctx,int (*unwatch)(void *,const char *));
bool z3_ws_lifecycle_frozen(const z3_ws_lifecycle *);
int z3_ws_lifecycle_quiesce(z3_ws_lifecycle *,const z3_ws_lifecycle_ops *,const char *);
int z3_ws_lifecycle_activate(z3_ws_lifecycle *,const z3_ws_lifecycle_ops *,const char *);
#endif

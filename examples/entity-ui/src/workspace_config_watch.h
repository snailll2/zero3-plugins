#ifndef Z3_WORKSPACE_CONFIG_WATCH_H
#define Z3_WORKSPACE_CONFIG_WATCH_H
#include "z3/types.h"
#include <stdbool.h>
/* One shared watch per configured native package, at most the existing eight
 * global UI Settings providers. Active and staged page ownership are separate.
 * UI owner thread only. No blocking IPC or live Runtime access. */
#define Z3_WS_CONFIG_MAX 8u
#define Z3_WS_CONFIG_JSON_MAX 4096u
typedef struct {char package[32];char *json;size_t len;} z3_ws_config_entry;
typedef struct {
 void *ctx;
 int (*supports)(void *,const char *);
 int (*watch)(void *,const char *);
 int (*unwatch)(void *,const char *);
 /* OK + NULL means explicitly disabled/default. NOT_FOUND/OFFLINE means no
  * confirmed new value; never replace a cached value on transport loss. */
 int (*snapshot)(void *,const char *,char **,size_t *);
} z3_ws_config_ops;
typedef struct {
 z3_ws_config_entry active[Z3_WS_CONFIG_MAX],stage[Z3_WS_CONFIG_MAX];
 size_t active_count,stage_count;bool staging,dirty;int fault;
} z3_ws_config_watch;
int z3_ws_config_begin(z3_ws_config_watch *);
int z3_ws_config_get(z3_ws_config_watch *,const z3_ws_config_ops *,const char *,char **,size_t *);
/* Commit only after a successful page build; abort releases staged watches. */
int z3_ws_config_finish(z3_ws_config_watch *,const z3_ws_config_ops *,bool commit);
int z3_ws_config_poll(z3_ws_config_watch *,const z3_ws_config_ops *,bool *changed);
int z3_ws_config_clear(z3_ws_config_watch *,const z3_ws_config_ops *);
#endif

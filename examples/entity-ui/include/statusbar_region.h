#ifndef Z3_STATUSBAR_REGION_H
#define Z3_STATUSBAR_REGION_H
#include "lvgl.h"
#include "z3/i18n.h"
#include "z3/widget_factory.h"
#include "yyjson.h"
/* Borrowed Editor status slot. UI owner only; host owns assets/subjects.
 * watch and unwatch must be paired, select returns canonical sensor IDs. */
typedef struct {
 lv_obj_t *root; z3_i18n *i18n; z3_binding_api binding;
 void *context;
 int (*watch)(void *,const char *),(*unwatch)(void *,const char *);
 int (*select)(void *,char ids[5][Z3_RESOURCE_ID_CAP]);
 const void *icons[5]; lv_subject_t *subjects[6];
 char sensor_ids[5][160];bool sensor_auto[5];unsigned sensor_valid;
} z3_statusbar;
void z3_statusbar_apply(z3_statusbar *,yyjson_val *);
void z3_statusbar_reset(z3_statusbar *);
void z3_statusbar_clock(z3_statusbar *);
void z3_statusbar_refresh(z3_statusbar *);
bool z3_statusbar_auto_refresh(z3_statusbar *);
void z3_statusbar_destroy(z3_statusbar *);
unsigned z3_statusbar_sensor_mask(const z3_statusbar *);
const char *z3_statusbar_sensor_entity(const z3_statusbar *,unsigned);
int z3_statusbar_connection(z3_statusbar *,int,int);
int z3_statusbar_sensor(z3_statusbar *,int,const char *);
#endif

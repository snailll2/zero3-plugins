#ifndef HA_FREE_LAYOUT_H
#define HA_FREE_LAYOUT_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Pass data validated from HA UI Studio free-layout JSON. 1 grid unit == width/cols or height/rows. */
typedef enum { HA_FL_ALWAYS=0, HA_FL_ONLY_ON=1, HA_FL_ONLY_OFF=2 } ha_fl_when_t;
typedef enum { HA_FL_ICON, HA_FL_TITLE, HA_FL_STATUS, HA_FL_POWER, HA_FL_VALUE,
  HA_FL_STEPPER, HA_FL_SLIDER, HA_FL_SEGMENTED, HA_FL_BUTTON, HA_FL_TEXT,
  HA_FL_FAN, HA_FL_CURTAIN } ha_fl_type_t;
typedef struct {
 const char *id;
 ha_fl_type_t type;
 float x,y,w,h;
 int priority, display_order, z_index;
 int min_width,min_height;
 ha_fl_when_t visible_when;
} ha_fl_item_t;
typedef struct {
 int cols,rows;int is_on;
 const ha_fl_item_t *items;
 size_t count;
} ha_fl_card_t;
typedef struct {int x,y,w,h,visible;size_t source_index;} ha_fl_rect_t;
/* Return visible count; 'out' is array of count rectangles, indexed like items. */
int ha_fl_resolve(const ha_fl_card_t *card,int target_width,int target_height,
                  ha_fl_rect_t *out,size_t out_count);
#ifdef __cplusplus
}
#endif
#endif

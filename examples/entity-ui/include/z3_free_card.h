#ifndef Z3_FREE_CARD_H
#define Z3_FREE_CARD_H
#include "ha_free_layout.h"
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
#define Z3_FREE_MAX_ITEMS 96
#define Z3_FREE_JSON_MAX_BYTES (128u * 1024u)
typedef struct {
    char id[48];
    char label[64];
    char text[160];
    char property[96];
    char action[48];
    char service[80];
    char align[12];
    char options[8][48];
    int option_count, selected;
    int label_lines;
} z3_free_item_meta_t;
typedef struct {
    char domain[40], entity_id[128], name[96], icon[96], align[12];
    int cols, rows, is_on, dock_controls, standard_header;
    size_t count;
    ha_fl_item_t elements[Z3_FREE_MAX_ITEMS];
    z3_free_item_meta_t meta[Z3_FREE_MAX_ITEMS];
    /* 卡片自定义文字颜色(2026-11-24):#rrggbb,空/非法回退主题色 */
    char name_color[16], sub_color[16], ctrl_color[16], icon_color[16];
    /* 卡片底色(2026-11-24):bg=开启态/bg_off=关闭态,空=主题卡色;
     * bg_alpha=底色不透明度 0-100(-1 视为 100),可透出整屏壁纸 */
    char bg[16], bg_off[16];
    int bg_alpha;
} z3_free_card_t;
/* Accepts one domain default config or Studio 5.0's cards[] export.
 * If domain is not NULL, find a matching card. Parsing is atomic. */
int z3_free_card_parse(const char *json, size_t len, const char *domain,
                        z3_free_card_t *out, char *err, size_t errcap);
int z3_free_card_load(const char *path, const char *domain,
                       z3_free_card_t *out, char *err, size_t errcap);
int z3_free_card_calculate(const z3_free_card_t *card,int width,int height,
                            ha_fl_rect_t *out,size_t capacity);
#ifdef __cplusplus
}
#endif
#endif

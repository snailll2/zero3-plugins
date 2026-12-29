#ifndef Z3_FREE_CARD_LVGL_H
#define Z3_FREE_CARD_LVGL_H
/* All APIs below MUST run on the LVGL owner thread. */
#include "lvgl.h"
#include "z3_free_card.h"
#include "z3/i18n.h"
struct z3_widget;
#ifdef __cplusplus
extern "C" {
#endif
typedef struct z3_free_card_view z3_free_card_view_t;
typedef void (*z3_free_card_action_fn)(void *user,const char *entity_id,
                    const char *element_id,const char *action,int value);
typedef const void *(*z3_free_card_asset_fn)(void *user,const char *asset_id);
typedef void (*z3_free_card_bg_click_fn)(void *user);
/* i18n is a borrowed, optional handle: built-in renderer text (placeholder
 * captions, offline status) resolves through z3_tr before the adapter's
 * localize pass runs. NULL keeps the built-in fallback text. */
z3_free_card_view_t *z3_free_card_mount(lv_obj_t *xml_card,
    const z3_free_card_t *spec,z3_free_card_action_fn action,
    z3_free_card_asset_fn asset,void *user,z3_i18n *i18n,
    struct z3_widget *host);
void z3_free_card_reflow(z3_free_card_view_t *view);
/* 卡片自定义背景图:bg_image=设备文件路径(/data/lvgl/cardbg/xx.png),最底层铺满 */
void z3_free_card_set_bg_image(z3_free_card_view_t *view,const char *path);
/* 强制重排:绕过 reflow 输入签名去重(修启动期中间态几何被 sig 挡住不自愈) */
void z3_free_card_force_reflow(z3_free_card_view_t *view);
void z3_free_card_set_power(z3_free_card_view_t *view,int on);
void z3_free_card_set_inline_style(z3_free_card_view_t *view,int style);
void z3_free_card_set_text(z3_free_card_view_t *view,const char *id,const char *text);
/* 动态图标(天气状态):asset 名走挂载时的 asset 解析器;同键不重复设置。 */
void z3_free_card_set_icon(z3_free_card_view_t *view,const char *asset_key);
void z3_free_card_set_value(z3_free_card_view_t *view,const char *id,int value);
void z3_free_card_set_reported_value(z3_free_card_view_t *view,const char *id,int value,int reported);
/* Real, capability-derived labels. Zero count means no selectable choices. */
int z3_free_card_set_options(z3_free_card_view_t *view,const char *id,
                               const char *const *labels,int count,int selected);
void z3_free_card_set_active(z3_free_card_view_t *view,int active);
/* 实体离线/不可用:保留已缓存的控件与数值,但整体置灰禁用(不可点) */
void z3_free_card_set_available(z3_free_card_view_t *view,int available);
void z3_free_card_reduce_motion(z3_free_card_view_t *view,int reduce);
void z3_free_card_refresh_theme(z3_free_card_view_t *view);
/* Background click (tap on card area outside controls) for detail open. */
void z3_free_card_set_bg_click(z3_free_card_view_t *view,
                                z3_free_card_bg_click_fn fn,void *user);
/* View memory is released by the XML card's LV_EVENT_DELETE callback. */
#ifdef __cplusplus
}
#endif
#endif

#ifndef Z3_LAYOUT_CONFIG_H
#define Z3_LAYOUT_CONFIG_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* Layout protocol v2. Keep limits bounded on an embedded 128 MB device. */
#define Z3_MAX_SCREENS 8
/* 64→32 (2026-11-17 内存专项):每槽位 z3_entity_state_t=10,784B(内嵌 9 个枚举表),
 * cfg 每槽 z3_card_config_t=2,852B —— 8×64 预留即 states 5.5MB + cfg 1.43MB。
 * 设备端(ic_layout_persist_valid)实际限 24 卡/屏,故收到 32(留余量),
 * states 5.5MB→2.8MB、cfg 1.43MB→0.73MB。
 * 32→48 (2026-12-10):每屏卡片上限随屏内二级菜单一起从 24 提到 48(每页共用本屏
 * 网格,6 页×8 卡或 4 页×12 卡)。states/cfg 都按实际用量提交(屏数×步长),固定
 * 数组只有每屏缓存的节点指针与 live 态(48×56B)。IC_HOME_COMP_MAX 必须同步 ≥48:
 * 老的布局结构体按卡片 id 供锁屏按键/物理按键/自动化查找,漏掉第 25 张起就失效。 */
#define Z3_MAX_COMPONENTS 48
/* 屏内二级菜单(2026-12-10):一块屏的卡片按"页"分组,内容区顶部的页签条切页。
 * 第一版只做顶部页签;placement 字段先占位,新增位置不改结构体布局。 */
#define Z3_MENU_PAGES_MAX 6
#define Z3_MAX_TRACKS 12
#define Z3_MAX_ACTIONS 4
#define Z3_MAX_JSON_BYTES (256u * 1024u)

typedef enum {
    Z3_CARD_ENTITY = 1, Z3_CARD_FEATURE, Z3_CARD_CLOCK, Z3_CARD_WEATHER,
    Z3_CARD_UDP_CMD, Z3_CARD_SHELL_CMD, Z3_CARD_INTERCOM,
    Z3_CARD_OVERVIEW, Z3_CARD_UNSUPPORTED
} z3_card_type_t;

/* 概览摘要卡(2026-12-10):一张卡聚合多个实体,面显"实体数/开启数",点击弹
 * 实体列表(可选按区域分组)。实体清单存 options.entities(字符串数组)。
 * 结构体里打包成 '\n' 分隔的一块(24×(127+1)=1944B < 2048):固定数组按
 * [id][128] 摆会是 3072B/卡,打包省 1KB 且校验同样简单。 */
#define Z3_OVERVIEW_ENT_MAX 24
#define Z3_OVERVIEW_BLOB 2048

typedef struct {
    char type[32];
    char label[56];
    char target[160];
    char value[80];
} z3_action_t;

typedef struct {
    char id[32], name[128], icon[80], style[48];
    char entity_id[180], domain[32], target[64];
    char bg_image[160];
    char bg[16], bg_off[16], border[16], name_color[16];
    char sub_color[16], ctrl_color[16];   /* 副标题/控制区文字颜色(2026-11-24) */
    char icon_color[16];                  /* 卡片图标颜色(2026-11-24) */
    int bg_alpha;                         /* 卡片底色不透明度 0-100,-1=未设置(100) */
    /* Original home_layout.json local widgets; stored for trusted executor lookup. */
    char city[48], udp_ip[48], udp_payload[160], command[160];
    int udp_port, udp_repeat;
    char cam_url[256];
    char intercom_uri[128], intercom_name[64];  /* per-card fixed SIP target */
    int intercom_call_mode;                    /* 0 dialpad, 1 fixed target */
    int cam_src;  /* 0:HA camera; 1:RTSP; never log credentials */
    /* 概览摘要卡:实体清单('\n' 分隔,entity_count 条,≤Z3_OVERVIEW_ENT_MAX);
     * group_by_area=列表弹窗按实体 area 自动分组 */
    char overview_entities[Z3_OVERVIEW_BLOB];
    int entity_count, group_by_area;
    int col, row, w, h, enabled;
    /* 屏内二级菜单:所在页的 id(空=第 0 页);page_index 是解析时按本屏菜单解析
     * 出的下标(无菜单的屏恒为 0)。卡片仍是本屏 components 数组里的一项,身份
     * 仍是(屏序号, 卡片序号)——按序号寻址的接口(网页预览点击、场景卡、控制回执)
     * 都不受影响。 */
    char page[24];
    int page_index;
    int show_actions, inline_style, show_name, state_border, action_mode;
    int motor_layout, show_light;
    int cover_show_slider; /* 1 default; enabled even on compact cards */
    int cover_animation; /* 0 off, 1 auto, 2 prefer (still subject to available space) */
    int cover_animation_min_height; /* minimum pixel tile height, clamped 260..600 */
    z3_card_type_t type;
    int action_count;
    z3_action_t actions[Z3_MAX_ACTIONS];
} z3_card_config_t;

typedef struct {
    char id[32], name[80], icon[80], background[160];
    /* 状态栏/导航栏自定义颜色(2026-11-24,#rrggbb,空=主题色):
     * sb_*=状态栏(时钟/日期/传感器文字与图标), nav_*=导航栏(文字与图标) */
    char sb_text[16], sb_icon[16], nav_text[16], nav_icon[16];
    int cols, rows, gap, card_count;
    int menu;  /* 本屏二级菜单在 layout.menus 里的下标,-1=没有菜单(原行为) */
    z3_card_config_t cards[Z3_MAX_COMPONENTS];
} z3_screen_config_t;

typedef struct {
    char id[24], name[48], icon[48];
} z3_menu_page_t;

typedef enum { Z3_MENU_TOP = 0 } z3_menu_placement_t;
typedef enum { Z3_MENU_PILL = 0, Z3_MENU_UNDERLINE = 1, Z3_MENU_TILE = 2 } z3_menu_style_t;

/* 屏内二级菜单。布局 JSON 里放在顶层 "menus":[] (每屏至多一项,用 "screen" 引用屏 id),
 * 不嵌在屏对象里:面板网页服务读布局用的是不分层级的文本扫描器,页对象里的
 * id/name/icon 嵌进屏对象会被当成屏自己的字段。 */
typedef struct {
    char screen[32];
    int placement;  /* z3_menu_placement_t */
    int style;      /* z3_menu_style_t */
    int size;       /* 页签条厚度 40..96,默认 48 */
    int gap;        /* 页签条与卡片区的间距 0..32,默认 8 */
    int page_count; /* 2..Z3_MENU_PAGES_MAX */
    z3_menu_page_t pages[Z3_MENU_PAGES_MAX];
} z3_menu_config_t;

typedef struct {
    int version, dark, screen_count, default_index;
    char theme[40], default_screen[32];
    z3_screen_config_t screens[Z3_MAX_SCREENS];
    int menu_count;  /* 0=没有屏启用二级菜单(原行为) */
    z3_menu_config_t menus[Z3_MAX_SCREENS];
} z3_layout_config_t;

/* Return 0 on success. errmsg always NUL-terminated, if errcap > 0. */
int z3_config_parse(const char * json, size_t size, z3_layout_config_t * out,
                     char * errmsg, size_t errcap);
int z3_config_load_file(const char * path, z3_layout_config_t * out,
                         char * errmsg, size_t errcap);
/* Missing file alone can use a safe default; malformed existing JSON is rejected. */
int z3_config_load_or_default(const char *path, z3_layout_config_t *out,
                               char *errmsg, size_t errcap);
/* Camera tile play key: bound entity id, otherwise the card id — the same rule
 * ic_home_layout uses when syncing camplay.json. entity_id is an array, so an
 * unbound card yields an empty string, never NULL. */
const char * z3_card_camera_key(const z3_card_config_t *card);
/* z3_settings_ui_validate rejects CAMERA_CONFIG/START with an empty key.
 * NULL/empty falls back to a fixed key so unbound RTSP cards still play. */
const char * z3_camera_play_key(const char *entity);
/* Predict real Grid tile bounds for runtime compact/normal/hero decisions.
 * Width/height are overall Grid object dimensions, excluding its padding. */
typedef struct {int x,y,w,h;} z3_rect_t;
int z3_grid_cell_rect(int width, int height, int cols, int rows, int gap,
                       int col, int row, int span_w, int span_h, z3_rect_t *r);
/* 屏内二级菜单几何(纯函数,网页设计器按同一公式画,测试逐项比对)。
 * 输入屏内容区尺寸 width×height(1024×600 屏为 896×484),输出:
 *   strip   页签条矩形;content 页内容矩形(卡片网格的尺寸,z3_grid_cell_rect 用它);
 *   items[] 每个页签的位置(页签条内)。等宽、左对齐、单页最宽 220、页间距 4。
 * 返回 0 成功;-1 = 放不下(调用方按"没有菜单"处理,卡片仍能显示)。 */
typedef struct {
    z3_rect_t strip, content;
    z3_rect_t items[Z3_MENU_PAGES_MAX];
} z3_menu_geometry_t;
int z3_menu_geometry(const z3_menu_config_t *menu, int width, int height,
                      z3_menu_geometry_t *g);
/* 页签文字按字号折算的最多字符数(与运行时 nav_fit_text 同一规则),超出截断加省略号。
 * 返回写入 dst 的字节数。 */
int z3_menu_fit_text(char *dst, size_t cap, const char *src, int max_px, int font_px);
#ifdef __cplusplus
}
#endif
#endif

#ifndef Z3_CARD_DOCK_LAYOUT_H
#define Z3_CARD_DOCK_LAYOUT_H
/* Pure, LVGL-independent control layout. Measurements are in layout pixels.
 * The same 12 px bottom inset is reserved across all Editor card tiers.
 * Each interactive row reserves >=44 px; never render a partial touch target. */
#define Z3_CARD_DOCK_BOTTOM 12
#define Z3_CARD_DOCK_TOUCH 44
#define Z3_CARD_DOCK_GAP 4
/* 空调卡两列下拉列标题行高(2026-11-22:模式/风速列上方各一行小字,设计器同款) */
#define Z3_CARD_DOCK_KIND_H 18
typedef struct {
    int primary;       /* render temperature/power stepper */
    int mode;          /* selectable HVAC mode */
    int fan;           /* selectable fan mode */
    int swing;         /* extra option row when there is genuine capacity */
    int fan_separate;  /* narrow but tall cards use the next 44px row */
    int primary_px;
    int row_px;
    int bottom_px;
} z3_card_dock_plan_t;
static inline z3_card_dock_plan_t z3_card_dock_plan(int width, int height,
        int tier, int has_primary, int has_mode, int has_fan, int has_swing) {
    z3_card_dock_plan_t p={0};
    p.row_px=Z3_CARD_DOCK_TOUCH;
    p.bottom_px=Z3_CARD_DOCK_BOTTOM;
    if(width<1||height<1)return p;
    /* 2026-11-22:小卡(tier0)预算放宽——原估算使 1x1 卡(≈336×170)永远出不了
     * 模式/选项行,与排版设计器承诺的卡片形态不一致(设计器无条件绘制模式行)。
     * 实测 3×2 网格风扇小卡本就能容纳两行选项,估算并非硬件极限。 */
    int head=tier>=2?52:tier==1?43:30;
    int status=tier>=2?29:tier==1?24:16;
    int pad_top=tier>=2?16:tier==1?12:6;
    int gap=tier>=2?7:tier==1?5:3;
    int gaps=tier>=2?3:(tier==1?3:2);
    int budget=height-pad_top-(tier>=2?Z3_CARD_DOCK_BOTTOM:8)-head-status-gaps*gap;
    /* Reserve room for primary first. In tiny tiles status remains visible. */
    p.primary_px=tier>=1?68:44;
    if(has_primary){
        if(budget<p.primary_px)return p;
        p.primary=1;
        budget-=p.primary_px;
    }
    /* The first option row may carry both mode and fan on wide cards.
     * Never show an unknown/unavailable capability as an actionable control. */
    if(budget<Z3_CARD_DOCK_TOUCH+Z3_CARD_DOCK_GAP)return p;
    if(has_mode){p.mode=1;budget-=Z3_CARD_DOCK_TOUCH+Z3_CARD_DOCK_GAP;}
    if(has_fan){
        /* 2026-11-22 用户实卡≈288px:两列下拉各≈129px 完全可用,
         * 共行阈值 320→230((w-30)/2≥60 的下拉最小宽约束) */
        if(p.mode && width>=230) p.fan=1; /* share the same 44px row */
        else if(budget>=Z3_CARD_DOCK_TOUCH+Z3_CARD_DOCK_GAP){
            p.fan=1;p.fan_separate=p.mode?1:0;
            budget-=Z3_CARD_DOCK_TOUCH+Z3_CARD_DOCK_GAP;
        }
    }
    if(has_swing && budget>=Z3_CARD_DOCK_TOUCH+Z3_CARD_DOCK_GAP)p.swing=1;
    return p;
}
#endif

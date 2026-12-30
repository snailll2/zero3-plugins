#ifndef Z3_CARD_HEADER_LAYOUT_H
#define Z3_CARD_HEADER_LAYOUT_H
#include "ha_free_layout.h"
/* 1x1 cells on 480x480 panels render around 105x98 logical px: use a tighter
 * header (icon 24, title 14px, no subtitle line, power button bottom-right). */
static inline int z3_card_tiny(int w,int h){return w<150&&h<140;}
/* Opt-in standard header. Custom free layouts keep their authored geometry. */
static inline void z3_card_header_layout(const ha_fl_item_t *items,size_t count,
        ha_fl_rect_t *rects,int w,int h){
    if(z3_card_tiny(w,h)){
        const int left=8,top=6,icon=24,gap=6,power=28;
        int has_power=0;
        for(size_t i=0;i<count;i++)if(items[i].type==HA_FL_POWER&&rects[i].visible)has_power=1;
        const int text_x=left+icon+gap;
        int text_end=w-left;
        if(text_end<text_x)text_end=text_x;
        for(size_t i=0;i<count;i++){
            ha_fl_rect_t *r=&rects[i];if(!r->visible)continue;
            if(items[i].type==HA_FL_ICON){r->x=left;r->y=top;r->w=icon;r->h=icon;}
            else if(items[i].type==HA_FL_POWER){r->x=w-left-power;r->y=h-left-power;r->w=power;r->h=power;}
            else if(items[i].type==HA_FL_TITLE){r->x=text_x;r->y=top+1;r->w=text_end-text_x;r->h=22;}
            else if(items[i].type==HA_FL_STATUS){r->x=left;r->y=h-left-18;r->w=w-2*left;r->h=18;}
            if((items[i].type==HA_FL_ICON||items[i].type==HA_FL_POWER||items[i].type==HA_FL_TITLE||items[i].type==HA_FL_STATUS) &&
               (r->x<0||r->y<0||r->x+r->w>w||r->y+r->h>h||r->w<=0))r->visible=0;
        }
        (void)has_power;
        return;
    }
    const int small=w<230||h<155;
    const int left=small?8:17,top=small?7:15,icon=small?32:42;
    const int power=small?34:46,gap=small?7:11;
    int has_power=0;
    for(size_t i=0;i<count;i++)if(items[i].type==HA_FL_POWER&&rects[i].visible)has_power=1;
    const int text_x=left+icon+gap;
    int text_end=w-(small?8:16)-(has_power?power+gap:0);
    if(text_end<text_x)text_end=text_x;
    for(size_t i=0;i<count;i++){
        ha_fl_rect_t *r=&rects[i];if(!r->visible)continue;
        if(items[i].type==HA_FL_ICON){r->x=left;r->y=top;r->w=icon;r->h=icon;}
        else if(items[i].type==HA_FL_POWER){r->x=w-(small?8:16)-power;r->y=top;r->w=power;r->h=power;}
        else if(items[i].type==HA_FL_TITLE){r->x=text_x;r->y=top+(small?0:3);r->w=text_end-text_x;r->h=26;}
        else if(items[i].type==HA_FL_STATUS){r->x=left;r->y=small?45:73;r->w=w-2*left;r->h=small?16:20;}
        if((items[i].type==HA_FL_ICON||items[i].type==HA_FL_POWER||items[i].type==HA_FL_TITLE||items[i].type==HA_FL_STATUS) &&
           (r->x<0||r->y<0||r->x+r->w>w||r->y+r->h>h||r->w<=0))r->visible=0;
    }
}
#endif

#ifndef Z3_ENUM_CHOICE_LAYOUT_H
#define Z3_ENUM_CHOICE_LAYOUT_H
/* The same rule is applied to HVAC and fan enumerations: a large card may show
 * ALL choices as >=56px buttons; an intermediate card uses a dropdown; an
 * unreadably small region gets no inline control and uses the detail panel. */
typedef enum {
    Z3_CHOICE_HIDDEN=0,
    Z3_CHOICE_DROPDOWN=1,
    Z3_CHOICE_BUTTONS=2
} z3_choice_layout_t;
static inline z3_choice_layout_t z3_choice_layout(int width,int count){
    if(width<60||count<2)return Z3_CHOICE_HIDDEN;
    if(count>32)return Z3_CHOICE_DROPDOWN; /* avoid integer overflow */
    return width>=count*56+(count-1)*3?
        Z3_CHOICE_BUTTONS:Z3_CHOICE_DROPDOWN;
}
#endif

#ifndef LUFIA2_MENU_REDRAW_H
#define LUFIA2_MENU_REDRAW_H

#include "sprite_loop_runtime.h"

typedef bool (*MenuRedrawChild)(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);

typedef struct MenuRedrawHost {
    MenuRedrawChild name_choice;
    MenuRedrawChild shop_choice;
    MenuRedrawChild window_request;
    MenuRedrawChild menu_wait;
    MenuRedrawChild sprite_frame;
    bool (*run_span)(CpuState *, uint32_t *, uint8_t, long *,
        uint64_t *, uint64_t *, DirectSpanRunner);
    DirectSpanRunner blink;
} MenuRedrawHost;

bool Lufia2RunMenuRedraw(const MenuRedrawHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

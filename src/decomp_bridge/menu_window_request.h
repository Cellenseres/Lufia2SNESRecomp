#ifndef LUFIA2_MENU_WINDOW_REQUEST_H
#define LUFIA2_MENU_WINDOW_REQUEST_H

#include "direct_continuation_runtime.h"
#include "sprite_loop_runtime.h"

typedef bool (*MenuWindowRequestChild)(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);

typedef struct MenuWindowRequestHost {
    bool (*run_span)(CpuState *, uint32_t *, uint8_t, long *,
        uint64_t *, uint64_t *, DirectSpanRunner);
    DirectSpanRunner string_call_frame;
    DirectSpanRunner string_begin;
    MenuWindowRequestChild resume_string;
    MenuWindowRequestChild resume_request;
} MenuWindowRequestHost;

bool Lufia2RunMenuWindowRequest(const MenuWindowRequestHost *host,
    CpuState *cpu, uint32_t *pc, long *steps, long cap, uint64_t *write_epoch,
    uint64_t *dynamic_epoch, int *result);

#endif

#ifndef LUFIA2_MENU_INPUT_RESUME_H
#define LUFIA2_MENU_INPUT_RESUME_H

#include "direct_continuation_runtime.h"

typedef struct MenuInputResumeHost {
    bool (*ready)(CpuState *);
    bool (*cursor_owned)(uint32_t, InterpPreOpcodeHook);
    bool (*redraw)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);
    bool (*button_span)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, bool);
} MenuInputResumeHost;

bool Lufia2RunMenuButtonsReset(const MenuInputResumeHost *host, CpuState *cpu,
    uint32_t *pc, long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch,
    int *result);
bool Lufia2RunMenuInputResume(const MenuInputResumeHost *host, CpuState *cpu,
    uint32_t *pc, long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch,
    int *result);

#endif

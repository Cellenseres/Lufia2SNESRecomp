#ifndef LUFIA2_MENU_SELECTION_RETURN_H
#define LUFIA2_MENU_SELECTION_RETURN_H

#include "cpu_state.h"
#include "snes/interp_bridge.h"

typedef bool (*MenuSelectionOwned)(uint32_t, InterpPreOpcodeHook);
typedef bool (*MenuSelectionChild)(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);

typedef struct MenuSelectionHost {
    bool (*boundary_ready)(const CpuState *, uint32_t, unsigned, long, long, MenuSelectionOwned);
    MenuSelectionOwned owns_hook;
    MenuSelectionChild menu_wait;
    MenuSelectionChild resume_field_reload;
} MenuSelectionHost;

bool Lufia2ResumeMenuSelection(const MenuSelectionHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

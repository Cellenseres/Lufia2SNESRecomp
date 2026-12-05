#ifndef LUFIA2_MENU_STATUS_CONTINUATION_H
#define LUFIA2_MENU_STATUS_CONTINUATION_H

#include "direct_continuation_runtime.h"

typedef bool (*MenuStatusHookOwner)(uint32_t, InterpPreOpcodeHook);

typedef struct MenuStatusHost {
    bool (*boundary_ready)(const CpuState *, uint32_t, unsigned, long, long, MenuStatusHookOwner);
    bool (*has_hook)(uint32_t, MenuStatusHookOwner);
    MenuStatusHookOwner number_hook;
    MenuStatusHookOwner item_hook;
    MenuStatusHookOwner equipment_hook;
    MenuStatusHookOwner palette_hook;
    void (*correct_palette_sound)(CpuState *, uint32_t);
    Interp816WriteWordHandler write_word;
} MenuStatusHost;

bool Lufia2ResumeMenuStatusLayer(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const MenuStatusHost *host);

#endif

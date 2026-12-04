#ifndef LUFIA2_SPECIAL_MENU_TIMING_H
#define LUFIA2_SPECIAL_MENU_TIMING_H

#include "cpu_state.h"
#include "lufia2/execution.h"

typedef Lufia2ExecutionResult (*Lufia2TimedMenuRoutine)(
    const Lufia2Memory *, Lufia2CpuState *, Lufia2PushedChildCall, void *);

RecompReturn Lufia2TimedMenuPaletteEntry(CpuState *cpu, uint32_t entry, Lufia2TimedMenuRoutine run);
RecompReturn Lufia2TimedSpecialMenuRun(CpuState *cpu, uint32_t entry);
RecompReturn Lufia2TimedSpecialMenuWindow(CpuState *cpu, uint32_t entry);

#endif

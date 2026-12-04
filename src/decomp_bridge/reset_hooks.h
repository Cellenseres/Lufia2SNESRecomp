#ifndef LUFIA2_RESET_HOOKS_H
#define LUFIA2_RESET_HOOKS_H

#include "cpu_state.h"
#include "snes/interp_bridge.h"

void Lufia2ResetEntryHook(CpuState *cpu, uint32_t pc);
bool Lufia2RunNativeResetEntry(CpuState *cpu, uint32_t entry, unsigned *progress);

#endif

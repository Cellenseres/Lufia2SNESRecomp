#ifndef LUFIA2_TEXT_HOOKS_H
#define LUFIA2_TEXT_HOOKS_H

#include "snes/interp_bridge.h"

void Lufia2TextStepHook(CpuState *cpu, uint32_t entry);
bool Lufia2TextStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

#endif

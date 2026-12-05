#ifndef LUFIA2_BATTLE_TIMER_HOOKS_H
#define LUFIA2_BATTLE_TIMER_HOOKS_H

#include "snes/interp_bridge.h"

void Lufia2BattleTimerStepHook(CpuState *cpu, uint32_t entry);
void Lufia2BattleTimerCallHook(CpuState *cpu, uint32_t entry);
bool Lufia2BattleTimerCallHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

#endif

#ifndef LUFIA2_BATTLE_ACTION_HOOKS_H
#define LUFIA2_BATTLE_ACTION_HOOKS_H

#include "snes/interp_bridge.h"

void Lufia2BattleActionRecordCopyHook(CpuState *cpu, uint32_t entry);
bool Lufia2BattleActionRecordCopyHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
void Lufia2BattleActionWorkCopyHook(CpuState *cpu, uint32_t entry);
bool Lufia2BattleActionWorkCopyHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
void Lufia2BattleActionClearHook(CpuState *cpu, uint32_t entry);

void Lufia2BattleActionParameterHook(CpuState *cpu, uint32_t entry);
bool Lufia2BattleActionParameterHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

void Lufia2BattleStatusRollHook(CpuState *cpu, uint32_t entry);
bool Lufia2BattleStatusRollHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

#endif

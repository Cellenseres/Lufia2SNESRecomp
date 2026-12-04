#ifndef LUFIA2_BATTLE_TARGET_HOOKS_H
#define LUFIA2_BATTLE_TARGET_HOOKS_H

#include "battle_target_marker_clock.h"
#include "battle_target_name_clock.h"
#include "snes/interp_bridge.h"

void Lufia2BattleTargetRecordHook(CpuState *cpu, uint32_t entry);
bool Lufia2BattleTargetRecordHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
void Lufia2BattleTargetNameHook(CpuState *cpu, uint32_t entry);
void Lufia2BattleTargetCursorHook(CpuState *cpu, uint32_t entry);
bool Lufia2BattleTargetCursorHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
void Lufia2BattleTargetInputHook(CpuState *cpu, uint32_t entry);
bool Lufia2BattleTargetInputHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
void Lufia2BattleTargetMarkerHook(CpuState *cpu, uint32_t entry);

#endif

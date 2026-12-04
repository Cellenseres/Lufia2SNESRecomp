#ifndef LUFIA2_BATTLE_TURN_HOOKS_H
#define LUFIA2_BATTLE_TURN_HOOKS_H

#include "snes/interp_bridge.h"

bool Lufia2ResultPhaseHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
void Lufia2ResultPhaseHook(CpuState *cpu, uint32_t entry);
bool Lufia2BattleQueueHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
void Lufia2BattleQueueStepHook(CpuState *cpu, uint32_t entry);
bool Lufia2BattleTilemapHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
void Lufia2BattleTilemapSpanHook(CpuState *cpu, uint32_t entry);
bool Lufia2BattleFillCellsHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
void Lufia2BattleFillCellsHook(CpuState *cpu, uint32_t entry);
bool Lufia2TurnDisplayRegionHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
uint32_t Lufia2TurnDisplayRegionEnd(uint32_t entry);
void Lufia2TurnDisplayRegionHook(CpuState *cpu, uint32_t entry);
bool Lufia2PartyInputHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
void Lufia2PartyInputStepHook(CpuState *cpu, uint32_t entry);

#endif

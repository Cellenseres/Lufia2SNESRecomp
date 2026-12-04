#ifndef LUFIA2_BATTLE_COMMAND_HOOKS_H
#define LUFIA2_BATTLE_COMMAND_HOOKS_H

#include "snes/interp_bridge.h"

void Lufia2BattleCommandInputHook(CpuState *cpu, uint32_t entry);
bool Lufia2BattleCommandInputHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
void Lufia2BattleCommandTileHook(CpuState *cpu, uint32_t entry);
void Lufia2BattleSelectedCommandTileHook(CpuState *cpu, uint32_t entry);
void Lufia2BattlePartyCommandTileHook(CpuState *cpu, uint32_t entry);
void Lufia2BattleContinuePartyCommandTilesHook(CpuState *cpu, uint32_t entry);
bool Lufia2BattleCommandTileHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
void Lufia2BattleCommandLoopHook(CpuState *cpu, uint32_t entry);
bool Lufia2BattleCommandLoopHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
void Lufia2BattleDisplayBlockHook(CpuState *cpu, uint32_t entry);
bool Lufia2BattleDisplayBlockHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2DecompBattleDisplayHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

#endif

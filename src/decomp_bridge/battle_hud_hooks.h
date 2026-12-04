#ifndef LUFIA2_BATTLE_HUD_HOOKS_H
#define LUFIA2_BATTLE_HUD_HOOKS_H

#include "battle_input_clock.h"
#include "snes/interp_bridge.h"

void Lufia2BattleFrameCellsHook(CpuState *cpu, uint32_t entry);
void Lufia2BattleFrameEndsWindowHook(CpuState *cpu, uint32_t entry);
void Lufia2BattleInputClockHook(CpuState *cpu, uint32_t entry);
void Lufia2BattleMultiplyWindowHook(CpuState *cpu, uint32_t entry);
void Lufia2BattleStatusStepHook(CpuState *cpu, uint32_t entry);
void Lufia2BattleWindowStepHook(CpuState *cpu, uint32_t entry);
void Lufia2DecimalDigitsStepHook(CpuState *cpu, uint32_t entry);
void Lufia2DivideBitSpanHook(CpuState *cpu, uint32_t entry);
void Lufia2GaugeStepHook(CpuState *cpu, uint32_t entry);
RecompReturn Lufia2TimedBattleWindow(CpuState *cpu, unsigned kind);
RecompReturn Lufia2TimedBattleDigits(CpuState *cpu);
RecompReturn Lufia2TimedBattleMultiply(CpuState *cpu);
RecompReturn Lufia2TimedBattleDivide(CpuState *cpu);
RecompReturn Lufia2TimedStatusDigits(CpuState *cpu);
RecompReturn Lufia2TimedBattleGauge(CpuState *cpu, bool label);
RecompReturn Lufia2TimedStatusDetail(CpuState *cpu);
RecompReturn Lufia2TimedStagedCommand(CpuState *cpu);
RecompReturn Lufia2TimedBattleFill(CpuState *cpu);
RecompReturn Lufia2TimedFilledWindow(CpuState *cpu, unsigned kind);
bool Lufia2BattleFrameEndsHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2BattleFrameRowHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2BattleMultiplyHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2BattleStatusStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2BattleWindowStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2DecimalDigitsHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2DivideBitHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2GaugeStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2DecompBattleInputHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

#endif

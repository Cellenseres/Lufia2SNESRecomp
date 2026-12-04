#ifndef LUFIA2_NMI_HOOKS_H
#define LUFIA2_NMI_HOOKS_H

#include "snes/interp_bridge.h"

struct Snes;
struct FixedSpanClock;
struct Lufia2CpuState;

void Lufia2BridgeExecutionCheckpoint(void *context, struct Lufia2CpuState *state, uint32_t pc);
void Lufia2NmiResumeHook(CpuState *cpu, uint32_t pc);
void Lufia2NmiPrepareFrameRestoreHook(CpuState *cpu, uint32_t pc);
void Lufia2NmiScrollFrontHook(CpuState *cpu, uint32_t entry);
void Lufia2NmiScrollPairHook(CpuState *cpu, uint32_t entry);
void Lufia2NmiTilemapStepHook(CpuState *cpu, uint32_t entry);
void Lufia2NmiDmaSetupHook(CpuState *cpu, uint32_t entry);
void Lufia2NmiJoypadGateHook(CpuState *cpu, uint32_t entry);
void Lufia2NmiUploadCheckHook(CpuState *cpu, uint32_t entry);
void Lufia2NmiPadStepHook(CpuState *cpu, uint32_t entry);
void Lufia2ScreenFadeRequestHook(CpuState *cpu, uint32_t entry);
void Lufia2ScreenFadeStepHook(CpuState *cpu, uint32_t entry);
void Lufia2BattleTimerStepHook(CpuState *cpu, uint32_t entry);
void Lufia2BattleTimerCallHook(CpuState *cpu, uint32_t entry);
void Lufia2BattleNmiCallbackHook(CpuState *cpu, uint32_t entry);
bool Lufia2NmiScrollFrontHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2NmiScrollPairHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2NmiTilemapStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2NmiDmaSetupHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2NmiJoypadGateHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2NmiUploadCheckHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2NmiPadStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2ScreenFadeRequestHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2ScreenFadeStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2BattleTimerCallHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2BattleNmiCallbackHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
void Lufia2NmiClockBeginOpcode(struct FixedSpanClock *clock);
uint8_t Lufia2NmiClockRead(void *context, uint32_t address);
void Lufia2NmiClockWrite(void *context, uint32_t address, uint8_t value);
bool Lufia2NmiUploadSupported(const CpuState *cpu);
RecompReturn Lufia2NmiRunUploads(CpuState *cpu);
bool Lufia2ScreenFadeClockHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

#endif

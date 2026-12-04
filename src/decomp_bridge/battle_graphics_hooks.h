#ifndef LUFIA2_BATTLE_GRAPHICS_HOOKS_H
#define LUFIA2_BATTLE_GRAPHICS_HOOKS_H

#include "ripple_word_clock.h"
#include "snes/interp_bridge.h"

uint32_t Lufia2HdmaBuilderEntry(unsigned mode);
void Lufia2BackgroundDecodeWordHook(CpuState *cpu, uint32_t entry);
void Lufia2HdmaBuilderHook(CpuState *cpu, uint32_t entry);
void Lufia2PrimaryWaveClockHook(CpuState *cpu, uint32_t entry);
void Lufia2RippleRowClockHook(CpuState *cpu, uint32_t entry);
void Lufia2RippleStepClockHook(CpuState *cpu, uint32_t entry);
void Lufia2RippleWordClockHook(CpuState *cpu, uint32_t entry);
void Lufia2RippleWordPhaseClockHook(CpuState *cpu, uint32_t entry);
void Lufia2WaveFillWordHook(CpuState *cpu, uint32_t entry);
void Lufia2SpriteOverlaysHook(CpuState *cpu, uint32_t entry);
void Lufia2SwirlRimStepHook(CpuState *cpu, uint32_t entry);
void Lufia2SwirlHdmaRowHook(CpuState *cpu, uint32_t entry);
void Lufia2SwirlHdmaDispatchHook(CpuState *cpu, uint32_t entry);
void Lufia2SwirlPartClockHook(CpuState *cpu, uint32_t entry);
bool Lufia2BackgroundWordHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2HdmaBuilderHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2RippleWordRowHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2RippleWordPhaseHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2SpriteOverlayHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2SwirlRimHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2SwirlHdmaHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

void Lufia2DissolveMaskHook(CpuState *cpu, uint32_t pc);
RecompReturn Lufia2DissolveSetup(CpuState *cpu);
RecompReturn Lufia2DissolveTransition(CpuState *cpu);

#endif

#ifndef LUFIA2_BATTLE_EFFECT_HOOKS_H
#define LUFIA2_BATTLE_EFFECT_HOOKS_H

#include "effect_clear_clock.h"
#include "effect_dispatch_clock.h"
#include "effect_frame_clock.h"
#include "snes/interp_bridge.h"

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_EFFECT_SLOT_STEPS)
#include "lufia2/battle_effect_slot_steps.h"
#endif

void Lufia2BattleEffectSlotHook(CpuState *cpu, uint32_t entry);
void Lufia2BattleEffectBeginSlotHook(CpuState *cpu, uint32_t entry);
void Lufia2BattleEffectDispatchHook(CpuState *cpu, uint32_t entry);
void Lufia2BattleEffectFrameHook(CpuState *cpu, uint32_t entry);
void Lufia2BattleEffectClearHook(CpuState *cpu, uint32_t entry);
void Lufia2BattleEffectBackgroundHook(CpuState *cpu, uint32_t entry);
bool Lufia2BattleEffectFrameHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
bool Lufia2BattleEffectBackgroundHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
uint32_t Lufia2BattleEffectBackgroundEnd(uint32_t entry);

#endif

#ifndef LUFIA2_ACTOR_SCENE_HOOKS_H
#define LUFIA2_ACTOR_SCENE_HOOKS_H

#include "actor_record_offsets_clock.h"
#include "snes/interp_bridge.h"

struct FixedSpanOpcode;
const struct FixedSpanOpcode *Lufia2ActorRecordOffsetTiming(void);

void Lufia2ActorFinePositionHook(CpuState *cpu, uint32_t entry);
bool Lufia2ActorFinePositionHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
void Lufia2ActorRecordOffsetsHook(CpuState *cpu, uint32_t entry);
bool Lufia2ActorRecordOffsetsHooksAllow(void);
void Lufia2ActorScenePresentationHook(CpuState *cpu, uint32_t entry);
bool Lufia2ActorScenePresentationHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
void Lufia2ActorSceneValueHook(CpuState *cpu, uint32_t entry);
bool Lufia2ActorSceneValueHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
void Lufia2ActorSlotPhaseHook(CpuState *cpu, uint32_t entry);

#endif

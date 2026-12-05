#ifndef LUFIA2_BATTLE_SCRIPT_STEPS_H
#define LUFIA2_BATTLE_SCRIPT_STEPS_H

#include "direct_continuation_runtime.h"

bool Lufia2EffectLeafUsesTimedMultiply(uint32_t entry);

bool Lufia2ResumeBattleScriptLeaf(const DirectContinuationRuntime *runtime, DirectAccountedSpan popup_span,
    CpuState *cpu, uint32_t *pc, long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

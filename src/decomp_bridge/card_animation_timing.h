#ifndef LUFIA2_CARD_ANIMATION_TIMING_H
#define LUFIA2_CARD_ANIMATION_TIMING_H

#include "cpu_state.h"

RecompReturn Lufia2TimedCardGameAnimation(CpuState *cpu, uint32_t entry);
bool Lufia2TimedCardGameAnimationReady(CpuState *cpu, uint32_t entry);

RecompReturn Lufia2TimedStakeAnimation(CpuState *cpu, uint32_t landing);
bool Lufia2TimedStakeAnimationReady(CpuState *cpu, uint32_t landing);

#endif

#ifndef LUFIA2_SPECIAL_FADE_TIMING_H
#define LUFIA2_SPECIAL_FADE_TIMING_H

#include "cpu_state.h"

RecompReturn Lufia2TimedSpecialMenuFade(CpuState *cpu, uint32_t entry);
bool Lufia2TimedSpecialMenuFadeReady(CpuState *cpu, uint32_t entry);

#endif

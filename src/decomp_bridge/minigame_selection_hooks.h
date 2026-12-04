#ifndef LUFIA2_MINIGAME_SELECTION_HOOKS_H
#define LUFIA2_MINIGAME_SELECTION_HOOKS_H

#include "cpu_state.h"

RecompReturn Lufia2TimedCardOpening(CpuState *cpu, uint32_t entry);
RecompReturn Lufia2TimedRoundSelection(CpuState *cpu, uint32_t entry);

#endif

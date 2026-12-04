#ifndef LUFIA2_MINIGAME_SELECTION_TIMING_H
#define LUFIA2_MINIGAME_SELECTION_TIMING_H

#include "minigame_timing_phase.h"

const MinigameTimingPhase *Lufia2FindCardOpeningPhase(uint16_t pc);
const MinigameTimingPhase *Lufia2FindRoundSelectionPhase(uint16_t pc);

#endif

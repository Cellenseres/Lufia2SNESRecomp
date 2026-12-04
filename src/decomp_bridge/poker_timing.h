#ifndef LUFIA2_POKER_TIMING_H
#define LUFIA2_POKER_TIMING_H

#include "minigame_timing_phase.h"

const MinigameTimingPhase *Lufia2FindPokerStakePhase(uint16_t pc);
const MinigameTimingPhase *Lufia2FindPokerAnimationPhase(uint16_t pc);

const MinigameTimingPhase *Lufia2FindPokerRunPhase(uint16_t pc);
const MinigameTimingPhase *Lufia2FindPokerPlayerPhase(uint16_t pc);

#endif

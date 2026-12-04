#ifndef LUFIA2_GAME_SESSION_TIMING_H
#define LUFIA2_GAME_SESSION_TIMING_H

#include "menu_phase_timing.h"

extern const FixedSpanOpcode lufia2_game_session_opcodes[];
const MenuPhaseTiming *Lufia2FindGameSessionPhase(uint16_t pc);

#endif

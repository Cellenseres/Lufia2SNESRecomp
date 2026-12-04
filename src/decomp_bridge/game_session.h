#ifndef LUFIA2_GAME_SESSION_H
#define LUFIA2_GAME_SESSION_H

#include "cpu_state.h"

RecompReturn Lufia2TimedCardGame(CpuState *cpu);
RecompReturn Lufia2TimedBoardGame(CpuState *cpu);

#endif

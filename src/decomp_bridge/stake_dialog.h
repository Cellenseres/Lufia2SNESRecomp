#ifndef LUFIA2_STAKE_DIALOG_H
#define LUFIA2_STAKE_DIALOG_H

#include "cpu_state.h"

RecompReturn Lufia2TimedCardGameStake(CpuState *cpu);
RecompReturn Lufia2TimedBoardGameStake(CpuState *cpu);

#endif

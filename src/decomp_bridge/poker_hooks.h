#ifndef LUFIA2_POKER_HOOKS_H
#define LUFIA2_POKER_HOOKS_H

#include "cpu_state.h"

RecompReturn Lufia2TimedPokerStake(CpuState *cpu, uint32_t entry);
RecompReturn Lufia2TimedPokerAnimation(CpuState *cpu, uint32_t entry);

RecompReturn Lufia2TimedPokerRun(CpuState *cpu, uint32_t entry);
RecompReturn Lufia2TimedPokerPlayer(CpuState *cpu, uint32_t entry);

#endif

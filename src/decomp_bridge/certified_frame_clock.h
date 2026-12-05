#ifndef LUFIA2_CERTIFIED_FRAME_CLOCK_H
#define LUFIA2_CERTIFIED_FRAME_CLOCK_H

#include "frame_returns.h"

bool Lufia2FrameClockBatchAllowed(bool require_quiescence);
bool Lufia2FrameClockApuBudgetFits(unsigned budget);
bool Lufia2FrameClockCanJoinApu(uint64_t first);
void Lufia2FrameClockAccountApu(struct CpuState *cpu, uint64_t master, bool progress);

#endif

#ifndef LUFIA2_BOARD_BORDER_TIMING_H
#define LUFIA2_BOARD_BORDER_TIMING_H

#include "cpu_state.h"

RecompReturn Lufia2TimedBoardDrawBorder(CpuState *cpu);
RecompReturn Lufia2TimedBoardClearBorder(CpuState *cpu);
RecompReturn Lufia2TimedBoardAdvanceFrame(CpuState *cpu);

#endif

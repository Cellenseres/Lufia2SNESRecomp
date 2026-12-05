#ifndef LUFIA2_NMI_DISPLAY_TIMING_H
#define LUFIA2_NMI_DISPLAY_TIMING_H

#include "cpu_state.h"

RecompReturn Lufia2TimedScreenFade(CpuState *cpu);
RecompReturn Lufia2TimedNmiScroll(CpuState *cpu, bool tilemaps_only);
RecompReturn Lufia2TimedTilemapDma(CpuState *cpu);
RecompReturn Lufia2TimedListedDma(CpuState *cpu);

#endif

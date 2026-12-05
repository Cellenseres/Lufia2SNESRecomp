#ifndef LUFIA2_FIELD_PAIRED_TIMING_H
#define LUFIA2_FIELD_PAIRED_TIMING_H

#include "cpu_state.h"

RecompReturn Lufia2TimedFieldTick(CpuState *cpu);
RecompReturn Lufia2TimedFieldRectangles(CpuState *cpu, uint32_t entry);
RecompReturn Lufia2TimedFieldStairs(CpuState *cpu);

#endif

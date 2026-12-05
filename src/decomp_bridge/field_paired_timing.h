#ifndef LUFIA2_FIELD_PAIRED_TIMING_H
#define LUFIA2_FIELD_PAIRED_TIMING_H

#include "cpu_state.h"

RecompReturn Lufia2TimedFieldTick(CpuState *cpu);
RecompReturn Lufia2TimedFieldRectangles(CpuState *cpu, uint32_t entry);
RecompReturn Lufia2TimedFieldStairs(CpuState *cpu);
RecompReturn Lufia2TimedFieldEffects(CpuState *cpu);
RecompReturn Lufia2TimedFieldTimer(CpuState *cpu);
RecompReturn Lufia2TimedFieldRequest(CpuState *cpu, uint32_t entry);
RecompReturn Lufia2TimedFieldIdle(CpuState *cpu);
RecompReturn Lufia2TimedFieldTrigger(CpuState *cpu);

#endif

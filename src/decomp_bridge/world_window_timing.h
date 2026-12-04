#ifndef LUFIA2_WORLD_WINDOW_TIMING_H
#define LUFIA2_WORLD_WINDOW_TIMING_H

#include "cpu_state.h"
#include "lufia2/execution.h"

typedef Lufia2ExecutionResult (*Lufia2WorldWindowRoutine)(
    const Lufia2Memory *, Lufia2CpuState *, Lufia2PushedChildCall, void *);

RecompReturn Lufia2TimedWorldPalette(CpuState *cpu);
RecompReturn Lufia2TimedWorldWindow(CpuState *cpu, uint32_t entry, Lufia2WorldWindowRoutine run);

#endif

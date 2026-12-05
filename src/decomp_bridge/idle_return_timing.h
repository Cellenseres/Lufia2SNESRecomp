#ifndef LUFIA2_IDLE_RETURN_TIMING_H
#define LUFIA2_IDLE_RETURN_TIMING_H

#include "cpu_state.h"
#include "lufia2/execution.h"

typedef Lufia2ExecutionResult (*Lufia2IdleReturnRoutine)(const Lufia2Memory *, Lufia2CpuState *);

RecompReturn Lufia2TimedIdleReturn(CpuState *cpu, uint32_t entry, Lufia2IdleReturnRoutine run);

#endif

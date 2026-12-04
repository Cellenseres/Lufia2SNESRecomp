#ifndef LUFIA2_EVENT_TIMING_H
#define LUFIA2_EVENT_TIMING_H

#include "cpu_state.h"
#include "lufia2/execution.h"

typedef Lufia2ExecutionResult (*Lufia2EventRoutine)(
    const Lufia2Memory *, Lufia2CpuState *, Lufia2PushedChildCall, void *);

RecompReturn Lufia2TimedEventTail(CpuState *cpu, uint32_t entry, Lufia2EventRoutine run);
RecompReturn Lufia2TimedEventRegion(CpuState *cpu, uint32_t entry, Lufia2EventRoutine run);
RecompReturn Lufia2TimedEventSlots(CpuState *cpu);

#endif

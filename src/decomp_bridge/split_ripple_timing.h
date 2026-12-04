#ifndef LUFIA2_SPLIT_RIPPLE_TIMING_H
#define LUFIA2_SPLIT_RIPPLE_TIMING_H

#include "cpu_state.h"

typedef enum SplitRippleOperation {
    LUFIA2_BUILD_SPLIT_RIPPLE_TABLE,
    LUFIA2_INITIALIZE_SPLIT_RIPPLE,
    LUFIA2_SELECT_RIPPLE_MODE,
    LUFIA2_INITIALIZE_RIPPLE,
} SplitRippleOperation;

RecompReturn Lufia2TimedSplitRipple(CpuState *cpu, SplitRippleOperation operation);

#endif

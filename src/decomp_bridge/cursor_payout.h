#ifndef LUFIA2_CURSOR_PAYOUT_H
#define LUFIA2_CURSOR_PAYOUT_H

#include "cpu_state.h"

typedef enum Lufia2CursorPayoutOperation {
    LUFIA2_CURSOR_LOAD_DEFINITION,
    LUFIA2_CURSOR_PUSH,
    LUFIA2_CURSOR_POP,
    LUFIA2_CURSOR_PAY_AWARD,
} Lufia2CursorPayoutOperation;

RecompReturn Lufia2TimedCursorPayout(CpuState *cpu, Lufia2CursorPayoutOperation operation);

#endif

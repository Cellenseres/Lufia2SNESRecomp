#ifndef LUFIA2_NATIVE_CALL_OWNER_CONTEXT_H
#define LUFIA2_NATIVE_CALL_OWNER_CONTEXT_H

#include "cpu_state.h"

typedef struct NativeCallOwnerContext {
    CpuState *cpu;
    long *steps;
    uint64_t *write_epoch;
    uint64_t *dynamic_epoch;
    long step_cap;
} NativeCallOwnerContext;

extern const NativeCallOwnerContext *const lufia2_native_call_owner;

#endif

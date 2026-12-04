#ifndef LUFIA2_NATIVE_WAIT_RUNTIME_H
#define LUFIA2_NATIVE_WAIT_RUNTIME_H

#include "cpu_state.h"

typedef struct NativeWaitBusTiming {
    uint64_t master_cycles;
    unsigned bus_cycles;
} NativeWaitBusTiming;

typedef struct NativeWaitRuntime {
    const uint64_t *dynamic_progress_epoch;
    bool (*admission_blocked)(void);
    bool (*trace_enabled)(void);
    long (*step_cap)(void);
    void (*begin_opcode)(CpuState *, NativeWaitBusTiming *);
    void (*finish_opcode)(CpuState *, const NativeWaitBusTiming *, unsigned);
    bool (*hook_window_ready)(void);
    bool (*resume_ready)(void);
    void (*yield_quiescent)(void);
    void (*flush_apu)(CpuState *);
    void (*resume_stopped)(CpuState *, uint32_t);
} NativeWaitRuntime;

extern const NativeWaitRuntime lufia2_native_wait_runtime;

#endif

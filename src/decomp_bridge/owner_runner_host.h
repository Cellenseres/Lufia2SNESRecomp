#ifndef LUFIA2_OWNER_RUNNER_HOST_H
#define LUFIA2_OWNER_RUNNER_HOST_H

#include "cpu_state.h"
#include "snes/interp816.h"

typedef struct NativeOwnerRunnerHost {
    const int *bridge_depth;
    int *apu_driving;
    int *bounce_stack_base;
    int *bounce_owner;
    int *next_deadline;
    int *unwind_active;
    int *unwind_owner;
    int *unwind_deadline;
    const uint32_t *unwind_pc;
    uint32_t *resume_pc;
    void (*read_registers)(const CpuState *, Interp816 *);
    void (*write_registers)(const Interp816 *, CpuState *);
    int (*owner_crossed)(uint16_t);
    unsigned long long *bounce_count;
    void (**bounce_hook)(uint32_t, int, int);
    void (*flush_apu)(CpuState *);
} NativeOwnerRunnerHost;

extern const NativeOwnerRunnerHost lufia2_owner_runner_host;

#endif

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

extern int g_recomp_stack_top;

typedef struct OwnerBounceScope {
    int apu_driving;
    int stack_base;
    int owner;
} OwnerBounceScope;

static inline OwnerBounceScope CaptureOwnerBounce(void) {
    const NativeOwnerRunnerHost *host = &lufia2_owner_runner_host;
    return (OwnerBounceScope){*host->apu_driving, *host->bounce_stack_base, *host->bounce_owner};
}

static inline void ActivateOwnerBounce(void) {
    const NativeOwnerRunnerHost *host = &lufia2_owner_runner_host;
    *host->apu_driving = 0;
    *host->bounce_stack_base = g_recomp_stack_top;
    *host->bounce_owner = *host->bridge_depth;
}

static inline OwnerBounceScope EnterOwnerBounce(void) {
    const OwnerBounceScope saved = CaptureOwnerBounce();
    ActivateOwnerBounce();
    return saved;
}

static inline void LeaveOwnerBounce(OwnerBounceScope saved) {
    const NativeOwnerRunnerHost *host = &lufia2_owner_runner_host;
    *host->bounce_owner = saved.owner;
    *host->bounce_stack_base = saved.stack_base;
    *host->apu_driving = saved.apu_driving;
}

#endif

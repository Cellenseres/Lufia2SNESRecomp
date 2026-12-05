#ifndef LUFIA2_FRAME_COUNTER_WAIT_H
#define LUFIA2_FRAME_COUNTER_WAIT_H

#include "cpu_state.h"
#include "snes/interp_bridge.h"

typedef bool (*FrameCounterHookOwned)(uint32_t, InterpPreOpcodeHook);
typedef bool (*FrameCounterResume)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);

typedef struct FrameCounterWaitHost {
    bool (*wait_ready)(CpuState *, uint32_t);
    bool (*interrupts_idle)(void);
    bool (*has_hook)(uint32_t, FrameCounterHookOwned);
    FrameCounterHookOwned world_owned;
    FrameCounterHookOwned field_owned;
    FrameCounterHookOwned logo_owned;
    FrameCounterResume frame_return;
    FrameCounterResume sprite_return;
    bool (*save_layer_caller)(const CpuState *, uint16_t);
    bool (*status_layer_caller)(const CpuState *, uint16_t);
    bool (*window_caller)(const CpuState *, uint16_t);
    bool (*logo_batch)(CpuState *, uint32_t, long *, long);
} FrameCounterWaitHost;

bool Lufia2RunFrameCounterWait(const FrameCounterWaitHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

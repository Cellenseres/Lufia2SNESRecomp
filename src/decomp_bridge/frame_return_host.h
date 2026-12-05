#ifndef LUFIA2_FRAME_RETURN_HOST_H
#define LUFIA2_FRAME_RETURN_HOST_H

#include "snes/interp_bridge.h"

typedef struct FrameReturnHook {
    uint32_t pc24;
    InterpPreOpcodeHook hook;
} FrameReturnHook;

typedef struct FrameReturnHost {
    const FrameReturnHook *hooks;
    const int *hook_count;
    const uint16_t *page_heads;
    const uint16_t *next_slot;
    const int *batch_allowed;
    const int *bus_timing_active;
    const unsigned *poll_opcode_budget;
    const uint64_t *continuous_read_epoch;
    const uint64_t *dynamic_progress_epoch;
    bool (*observers_active)(void);
    const int *interrupt_blocked;
    const int *auto_quiescent;
    uint64_t *apu_pending_master;
    uint64_t (*apu_flush_threshold)(void);
    void (*flush_apu)(CpuState *);
} FrameReturnHost;

extern const FrameReturnHost lufia2_frame_return_host;

void Lufia2DecompFrameReturnContinue(long *steps, int auto_quiescent,
    uint64_t *write_epoch, uint64_t *dynamic_epoch);

#endif

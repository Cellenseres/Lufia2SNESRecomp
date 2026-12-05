#ifndef LUFIA2_FRAME_PAIRED_CALLS_H
#define LUFIA2_FRAME_PAIRED_CALLS_H

#include "cpu_state.h"

typedef struct FramePairedCallContext {
    const struct CpuState *cpu;
    uint32_t entry;
    bool blocked;
    long *steps;
    uint64_t *write_epoch;
    uint64_t *dynamic_epoch;
} FramePairedCallContext;

typedef struct FramePairedCallHost {
    FramePairedCallContext *context;
    uint32_t *return_pc;
    int *auto_quiescent;
} FramePairedCallHost;

extern const FramePairedCallHost lufia2_paired_call_host;

bool FramePairedActionCopyBlocked(uint32_t entry, bool automatic, bool observed, long opcodes_left);
bool FramePairedCallBlocked(uint32_t entry, bool interrupt_owner,
    bool auto_quiescent, bool observed, long opcodes_left);
bool FramePairedBattleCall(uint32_t entry);
bool FramePairedCallTracks(uint32_t entry);

#endif

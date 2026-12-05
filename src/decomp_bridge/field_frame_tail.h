#ifndef LUFIA2_FIELD_FRAME_TAIL_H
#define LUFIA2_FIELD_FRAME_TAIL_H

#include "cpu_state.h"
#include "snes/interp_bridge.h"

typedef bool (*FieldFrameTailChild)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);

typedef struct FieldFramePollHost {
    bool (*deadline_reached)(const CpuState *);
    bool (*counter_wait_owned)(uint32_t, InterpPreOpcodeHook);
} FieldFramePollHost;

typedef struct FieldFrameTailHost {
    FieldFrameTailChild status_request;
    FieldFrameTailChild resume_wait;
} FieldFrameTailHost;

bool Lufia2RunFieldFrameEnd(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2RunFieldFrameWait(const FieldFramePollHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeFieldFrameTail(const FieldFrameTailHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

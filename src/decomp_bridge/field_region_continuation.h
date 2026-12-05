#ifndef LUFIA2_FIELD_REGION_CONTINUATION_H
#define LUFIA2_FIELD_REGION_CONTINUATION_H

#include "field_region_owner.h"
#include "snes/interp_bridge.h"

typedef struct FieldRegionContinuationHost {
    FieldRegionOwnerFlow (*run_owner)(CpuState *, uint32_t *, long *, long,
        uint64_t *, uint64_t *, bool, bool, int *);
    bool (*trigger_exit)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *);
    bool (*resume_frame)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);
    bool (*counter_wait_owned)(uint32_t, InterpPreOpcodeHook);
} FieldRegionContinuationHost;

extern const FieldRegionContinuationHost lufia2_field_region_continuation_host;

bool Lufia2ResumeFieldRegionTail(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2RunFieldRegionScriptCall(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

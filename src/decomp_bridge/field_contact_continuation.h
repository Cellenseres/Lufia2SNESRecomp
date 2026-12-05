#ifndef LUFIA2_FIELD_CONTACT_CONTINUATION_H
#define LUFIA2_FIELD_CONTACT_CONTINUATION_H

#include "direct_continuation_runtime.h"

typedef bool (*FieldContactResume)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);

typedef struct FieldContactRuntime {
    const DirectContinuationRuntime *timing;
    DirectFieldCallFlow (*contact_tail)(CpuState *, uint32_t *, long *, long,
        uint64_t *, uint64_t *, uint16_t, uint16_t, int *);
    bool (*owns_trigger_hook)(uint32_t, InterpPreOpcodeHook);
    FieldContactResume frame_tail;
    FieldContactResume region_trigger;
    FieldContactResume region_tail;
} FieldContactRuntime;

bool Lufia2ResumeFieldContact(const FieldContactRuntime *runtime, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2RunFieldIdleBody(const FieldContactRuntime *runtime, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

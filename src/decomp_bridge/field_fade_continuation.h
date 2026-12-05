#ifndef LUFIA2_FIELD_FADE_CONTINUATION_H
#define LUFIA2_FIELD_FADE_CONTINUATION_H

#include "cpu_state.h"

typedef bool (*FieldFadeChild)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);

typedef struct FieldFadeChildren {
    FieldFadeChild wait;
    FieldFadeChild region_tail;
} FieldFadeChildren;

bool Lufia2IsFieldFadeWaitCaller(const CpuState *cpu);
bool Lufia2ResumeFieldColourFade(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const FieldFadeChildren *children);
bool Lufia2ResumeFieldFadeEpilogue(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const FieldFadeChildren *children);
bool Lufia2ResumeFieldMapFadeOut(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const FieldFadeChildren *children);
bool Lufia2ResumeFieldFadeDecision(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const FieldFadeChildren *children);

#endif

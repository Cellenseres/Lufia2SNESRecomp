#ifndef LUFIA2_FIELD_FADE_CONTINUATION_H
#define LUFIA2_FIELD_FADE_CONTINUATION_H

#include "cpu_state.h"

typedef bool (*FieldFadeChild)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);

typedef struct FieldFadeChildren {
    FieldFadeChild wait;
    FieldFadeChild region_tail;
} FieldFadeChildren;

typedef enum FieldFadeFlow {
    FIELD_FADE_CONTINUE,
    FIELD_FADE_INCOMPLETE,
    FIELD_FADE_FINISHED,
} FieldFadeFlow;

bool Lufia2ResumeItemNoticeColourEffects(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

FieldFadeFlow Lufia2RouteFieldFade(const FieldFadeChildren *children, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

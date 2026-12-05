#ifndef LUFIA2_FIELD_SCREEN_CONTINUATION_H
#define LUFIA2_FIELD_SCREEN_CONTINUATION_H

#include "direct_continuation_runtime.h"

typedef struct FieldScreenHost {
    bool (*resume_decompression)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);
    DirectFieldCallFlow (*resume_window_timer)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);
    int (*bounce_target_excluded)(uint32_t);
} FieldScreenHost;

bool Lufia2ResumeScenePalette(const FieldScreenHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2RunFieldScreenTick(const FieldScreenHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

DirectFieldCallFlow Lufia2ResumeIdleScreenEffects(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

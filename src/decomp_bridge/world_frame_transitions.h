#ifndef LUFIA2_WORLD_FRAME_TRANSITIONS_H
#define LUFIA2_WORLD_FRAME_TRANSITIONS_H

#include "direct_continuation_runtime.h"
#include "world_frame_owner.h"

typedef struct WorldFrameTransitionHost {
    bool (*transition_owner_ready)(void);
    bool (*resume_scheduler_wait)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);
    bool (*owns_counter_wait)(uint32_t, InterpPreOpcodeHook);
} WorldFrameTransitionHost;

bool Lufia2ResumeWorldDisplayDelay(const WorldFrameTransitionHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeWorldSceneGate(const WorldFrameTransitionHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeWorldRegionDisplay(const WorldFrameTransitionHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeWorldFrameTransitions(const WorldFrameTransitionHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

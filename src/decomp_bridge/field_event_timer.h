#ifndef LUFIA2_FIELD_EVENT_TIMER_H
#define LUFIA2_FIELD_EVENT_TIMER_H

#include "direct_continuation_runtime.h"

typedef struct FieldEventTimerHost {
    int (*yield_bounce_enabled)(void);
    bool (*resume_actor_record)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, uint16_t, uint32_t);
    bool (*resume_region_trigger)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);
} FieldEventTimerHost;

bool Lufia2SceneTransitionEventTimerFrame(const CpuState *cpu, uint16_t stack);
bool Lufia2RunFieldEventTimerBody(const FieldEventTimerHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, bool owned_active_slot, int *result);
bool Lufia2ResumeFieldEventTimer(const FieldEventTimerHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2RunDueFieldEventTimerSlot(const FieldEventTimerHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);


#endif

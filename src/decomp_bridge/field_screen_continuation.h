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

typedef enum FieldScreenRouteFlow {
    FIELD_SCREEN_ROUTE_CONTINUE,
    FIELD_SCREEN_ROUTE_INCOMPLETE,
    FIELD_SCREEN_ROUTE_FINISHED,
} FieldScreenRouteFlow;

typedef bool (*FieldScreenTimedChild)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);

typedef struct FieldScreenRoutes {
    const FieldScreenHost *screen;
    FieldScreenTimedChild resume_actor_slots;
    FieldScreenTimedChild resume_reward;
    FieldScreenTimedChild resume_region;
    void (*resume_player_probe)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *);
    bool (*resume_movement_probe)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);
} FieldScreenRoutes;

FieldScreenRouteFlow Lufia2RunFieldScreenRoutes(const FieldScreenRoutes *routes, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

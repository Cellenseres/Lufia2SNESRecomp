#ifndef LUFIA2_MAP_FADE_RECOVERY_H
#define LUFIA2_MAP_FADE_RECOVERY_H

#include "field_fade_continuation.h"
#include "map_graphics_continuation.h"
#include "scene_actor_continuation.h"

typedef struct MapFadeRecoveryHost {
    SceneActorRecordContinuation resume_record;
    FieldFadeChild resume_event_timer;
    MapDecompressionContinuation resume_decompression;
    void (*resume_probe)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *);
    bool (*resume_rebuild)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *,
        SceneActorRecordContinuation);
    FieldFadeChild resume_fine_position;
    FieldFadeChild resume_wait;
} MapFadeRecoveryHost;

bool Lufia2ResumeMapFadeComplete(const MapFadeRecoveryHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeMapLateFadeReturn(const MapFadeRecoveryHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

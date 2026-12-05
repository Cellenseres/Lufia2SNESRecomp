#ifndef LUFIA2_MAP_RELOAD_PRESENTATION_H
#define LUFIA2_MAP_RELOAD_PRESENTATION_H

#include "scene_actor_continuation.h"

bool Lufia2ResumeMapReloadPresentation(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    SceneActorRecordContinuation resume_record);
bool Lufia2ResumeDirectReloadTilemap(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

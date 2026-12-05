#ifndef LUFIA2_SCENE_ACTOR_CONTINUATION_H
#define LUFIA2_SCENE_ACTOR_CONTINUATION_H

#include "cpu_state.h"

typedef bool (*SceneActorRecordContinuation)(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, uint16_t, uint32_t);

bool Lufia2ResumeDirectSceneFinePosition(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeDirectSceneActorRebuild(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    SceneActorRecordContinuation resume_record);
bool Lufia2ResumeDirectMapTransitionActorFlags(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

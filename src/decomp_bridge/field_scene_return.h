#ifndef LUFIA2_FIELD_SCENE_RETURN_H
#define LUFIA2_FIELD_SCENE_RETURN_H

#include "field_fade_continuation.h"

typedef struct FieldSceneDisplayHost {
    FieldFadeChild resume_field_wait;
    FieldFadeChild resume_event_timer;
    bool (*write_word)(void *, uint32_t, uint32_t, uint16_t, bool);
} FieldSceneDisplayHost;

bool Lufia2ResumeFieldSceneFade(const FieldSceneDisplayHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeFieldSceneBrightness(const FieldSceneDisplayHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeFieldSceneDisplay(const FieldSceneDisplayHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

#ifndef LUFIA2_FIELD_FRAME_SERVICES_H
#define LUFIA2_FIELD_FRAME_SERVICES_H

#include "direct_continuation_runtime.h"

typedef bool (*FieldFrameService)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);
typedef DirectFieldCallFlow (*FieldFrameServiceCall)(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);

typedef struct FieldFrameServicesHost {
    int (*frame_boundary)(Interp816 *, uint32_t, uint8_t);
    FieldFrameService finish_frame;
    FieldFrameService resume_status;
    FieldFrameService wait;
    FieldFrameServiceCall resume_menu;
    FieldFrameServiceCall resume_window_timer;
    FieldFrameServiceCall resume_idle_effects;
    FieldFrameServiceCall resume_text;
    FieldFrameServiceCall resume_actor_slots;
    bool (*screen_tick)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);
    void (*enter_actor_slots)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *);
    bool (*run_instructions)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *, uint32_t, uint32_t);
    DirectFieldCallFlow (*run_trigger)(CpuState *, uint32_t *, long *, long,
        uint64_t *, uint64_t *, uint16_t, int *);
} FieldFrameServicesHost;

bool Lufia2RunFieldFrameServices(const FieldFrameServicesHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

typedef enum FieldFramePreludeFlow {
    FIELD_FRAME_PRELUDE_CONTINUE,
    FIELD_FRAME_PRELUDE_INCOMPLETE,
    FIELD_FRAME_PRELUDE_FINISHED,
} FieldFramePreludeFlow;

typedef bool (*FieldFramePreludeChild)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);

typedef struct FieldFramePreludeHost {
    const FieldFrameServicesHost *services;
    long (*step_cap)(void);
    FieldFramePreludeChild resume_scene_display;
    FieldFramePreludeChild resume_text_countdown;
    FieldFramePreludeChild resume_text_expiry;
    FieldFramePreludeChild run_services;
    bool (*run_instructions)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *, uint32_t, uint32_t);
} FieldFramePreludeHost;

FieldFramePreludeFlow Lufia2RunFieldFramePrelude(const FieldFramePreludeHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

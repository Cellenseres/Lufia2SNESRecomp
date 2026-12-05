#ifndef LUFIA2_FIELD_SCHEDULER_CONTINUATION_H
#define LUFIA2_FIELD_SCHEDULER_CONTINUATION_H

#include "battle_opening.h"
#include "battle_scheduler.h"
#include "field_frame_wait_return.h"
#include "field_scene_return.h"
#include "menu_presentation.h"
#include "name_dialog_continuation.h"
#include "world_frame_transitions.h"

typedef struct FieldSchedulerContinuationHost {
    FieldSchedulerChild run_wait;
    FieldSchedulerChild resume_decompression;
    FieldFrameWaitChild name_counter;
    const FieldSceneDisplayHost *scene_display;
    const NameDialogHost *name_dialog;
    const BattleOpeningHost *battle_opening;
    const BattleCommandContinuation *battle_command;
    const BattleSchedulerHost *battle;
    const WorldFrameTransitionHost *world;
    bool (*resume_world)(const WorldFrameTransitionHost *, CpuState *, uint32_t *, long *,
        uint64_t *, uint64_t *, int *);
    MenuFadeContinuationHost menu_fade;
} FieldSchedulerContinuationHost;

bool Lufia2RunFieldSchedulerContinuation(const FieldSchedulerContinuationHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

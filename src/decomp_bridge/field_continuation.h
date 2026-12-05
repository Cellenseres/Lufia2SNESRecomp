#ifndef LUFIA2_FIELD_CONTINUATION_H
#define LUFIA2_FIELD_CONTINUATION_H

#include "field_contact_continuation.h"
#include "field_fade_continuation.h"
#include "field_frame_services.h"
#include "field_player_continuation.h"
#include "field_player_slot.h"
#include "field_screen_continuation.h"
#include "field_ui_requests.h"

typedef struct FieldContinuationHost {
    FieldFramePreludeHost prelude;
    FieldRegionRoutes region;
    FieldFadeChildren fade;
    FieldScreenRoutes screen;
    FieldContactRoutes contact;
    FieldFadeFlow (*route_fade)(const FieldFadeChildren *, CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);
    FieldScreenRouteFlow (*run_screen)(const FieldScreenRoutes *, CpuState *, uint32_t *, long *,
        uint64_t *, uint64_t *, int *);
    bool (*resume_status_item)(FieldUiResumeFrame, CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);
    FieldPlayerFlow (*dispatch_player)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);
    bool (*resume_player_epilogue)(PlayerSlotTraversal, CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);
    PlayerSlotTraversal run_actor_slots;
    FieldFramePreludeChild resume_frame_services;
} FieldContinuationHost;

bool Lufia2RunFieldContinuation(const FieldContinuationHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

#ifndef LUFIA2_FIELD_CONTACT_CONTINUATION_H
#define LUFIA2_FIELD_CONTACT_CONTINUATION_H

#include "direct_continuation_runtime.h"

typedef bool (*FieldContactResume)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);

typedef struct FieldContactRuntime {
    const DirectContinuationRuntime *timing;
    DirectFieldCallFlow (*contact_tail)(CpuState *, uint32_t *, long *, long,
        uint64_t *, uint64_t *, uint16_t, uint16_t, int *);
    bool (*owns_trigger_hook)(uint32_t, InterpPreOpcodeHook);
    FieldContactResume frame_tail;
    FieldContactResume region_trigger;
    FieldContactResume region_tail;
} FieldContactRuntime;

bool Lufia2ResumeFieldContact(const FieldContactRuntime *runtime, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2RunFieldIdleBody(const FieldContactRuntime *runtime, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

typedef struct FieldContactRoutes {
    const FieldContactRuntime *contact;
    FieldContactResume event_timer_slot;
    FieldContactResume resume_event_timer;
    bool (*select_contact)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *);
    int (*contact_opcode)(Interp816 *, uint32_t, uint8_t);
    FieldContactResume region_tail;
    bool (*owns_region_hook)(uint32_t, InterpPreOpcodeHook);
    FieldContactResume run_region_script;
} FieldContactRoutes;

bool Lufia2RunFieldContactRoutes(const FieldContactRoutes *routes, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

typedef enum FieldRegionRouteFlow {
    FIELD_REGION_ROUTE_CONTINUE,
    FIELD_REGION_ROUTE_INCOMPLETE,
    FIELD_REGION_ROUTE_FINISHED,
} FieldRegionRouteFlow;

typedef struct FieldRegionRoutes {
    const FieldContactRuntime *contact;
    FieldContactResume run_script_call;
    FieldContactResume frame_tail;
    bool (*run_region_hook)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *,
        bool (*)(uint32_t, InterpPreOpcodeHook));
    bool (*owns_region_hook)(uint32_t, InterpPreOpcodeHook);
    int (*run_region_boundary)(Interp816 *, uint32_t, uint8_t);
} FieldRegionRoutes;

FieldRegionRouteFlow Lufia2RunFieldRegionRoutes(const FieldRegionRoutes *routes, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

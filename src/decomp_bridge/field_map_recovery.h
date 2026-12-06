#ifndef LUFIA2_FIELD_MAP_RECOVERY_H
#define LUFIA2_FIELD_MAP_RECOVERY_H

#include "direct_continuation_runtime.h"
#include "map_fade_recovery.h"

typedef struct FieldMapRecoveryHost {
    const MapFadeRecoveryHost *fade;
    DirectFieldCallFlow (*run_actor_slots)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);
    bool (*owns_actor_slot)(uint32_t, InterpPreOpcodeHook);
    DirectFieldCallFlow (*run_trigger_front)(CpuState *, uint32_t *, long *, long,
        uint64_t *, uint64_t *, uint16_t, int *);
    bool (*timer_frame_matches)(const CpuState *, uint16_t);
    FieldFadeChild resume_event_timer;
    FieldFadeChild resume_item_notice;
    FieldFadeChild resume_item_notice_cell;
    bool (*run_event_timer_body)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, bool, int *);
    bool (*owns_map_poll)(uint32_t, InterpPreOpcodeHook);
    void (*resume_probe)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *);
    bool (*resume_wait)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, uint16_t, uint32_t, int *);
} FieldMapRecoveryHost;

bool Lufia2ResumeMapRecoveryWait(CpuState *cpu, uint32_t *pc, long *steps, long cap, uint64_t *write_epoch,
    uint64_t *dynamic_epoch, uint16_t expected_stack, uint32_t caller, int *result);
bool Lufia2ResumeFieldReloadCaller(const FieldMapRecoveryHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeRecoveryActorSlotStart(const FieldMapRecoveryHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

bool Lufia2ResumeRewardRecovery(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

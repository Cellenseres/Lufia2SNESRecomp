#ifndef LUFIA2_FIELD_TRIGGER_CONTINUATION_H
#define LUFIA2_FIELD_TRIGGER_CONTINUATION_H

#include "direct_continuation_runtime.h"
#include "field_region_owner.h"

typedef bool (*FieldTriggerResume)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);

typedef struct FieldTriggerHost {
    FieldTriggerResume resume_event_timer;
    FieldTriggerResume resume_idle;
    FieldTriggerResume resume_region_script;
    void (*resume_player_probe)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *);
    FieldRegionOwnerFlow (*resume_region_owner)(CpuState *, uint32_t *, long *, long,
        uint64_t *, uint64_t *, bool, bool, int *);
    bool resume_graphics;
    bool resume_return;
    bool resume_region_children;
} FieldTriggerHost;

bool Lufia2RunFieldTriggerExitStep(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch);
int Lufia2RunFieldContactOpcode(Interp816 *registers, uint32_t site, uint8_t opcode);
DirectFieldCallFlow Lufia2RunFieldContactTail(const FieldTriggerHost *host, CpuState *cpu,
    uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint16_t parent_stack,
    uint16_t return_word, int *result);
bool Lufia2RunFieldContactSelection(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch);
DirectFieldCallFlow Lufia2RunFieldTriggerFront(const FieldTriggerHost *host, CpuState *cpu,
    uint32_t *pc, long *steps, long step_cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, uint16_t return_word, int *result);
bool Lufia2ResumeFieldRegionTrigger(const FieldTriggerHost *host, CpuState *cpu,
    uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

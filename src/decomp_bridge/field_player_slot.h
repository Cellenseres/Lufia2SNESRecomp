#ifndef LUFIA2_FIELD_PLAYER_SLOT_H
#define LUFIA2_FIELD_PLAYER_SLOT_H

#include "direct_continuation_runtime.h"

typedef DirectFieldCallFlow (*PlayerSlotTraversal)(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);

DirectFieldCallFlow Lufia2RunPlayerSlotContinuation(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint16_t parent_stack, int *result);
bool Lufia2ResumePlayerSlotEpilogue(PlayerSlotTraversal resume_slots, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

#ifndef LUFIA2_ACTOR_RECORD_CONTINUATION_H
#define LUFIA2_ACTOR_RECORD_CONTINUATION_H

#include "direct_continuation_runtime.h"

bool Lufia2ResumeActorRecord(CpuState *cpu, uint32_t *pc, long *steps,
    long step_cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint16_t parent_stack, uint32_t return_pc);
void Lufia2RunActorRecordCallerTail(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch);
void Lufia2ResumeNestedActorRecord(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch);
void Lufia2ResumeFieldPlayerProbe(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch);
void Lufia2RunActorPlayerProbe(CpuState *cpu, uint32_t *pc, long *steps, long step_cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, uint16_t parent_stack);

#endif

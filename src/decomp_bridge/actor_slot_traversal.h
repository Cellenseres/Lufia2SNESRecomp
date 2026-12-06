#ifndef LUFIA2_ACTOR_SLOT_TRAVERSAL_H
#define LUFIA2_ACTOR_SLOT_TRAVERSAL_H

#include "direct_continuation_runtime.h"
#include "field_item_notice_frame.h"

static inline bool Lufia2ItemNoticeActorSlotFrame(const CpuState *cpu) {
    return Lufia2ItemNoticeRecoveryFrame(cpu, 0x1fe9u) &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1feau) == 0x8381a7u;
}

static inline bool Lufia2ActorSlotDataBank(const CpuState *cpu) {
    return cpu->DB == 0x83u || Lufia2ItemNoticeActorSlotFrame(cpu);
}

typedef struct ActorSlotTraversalHost {
    bool (*resume_record)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, uint16_t, uint32_t);
    void (*resume_nested_record)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *);
    DirectFieldCallFlow (*resume_player)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, uint16_t, int *);
    void (*resume_probe)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, uint16_t);
} ActorSlotTraversalHost;

DirectFieldCallFlow Lufia2RunActorSlotTraversal(const ActorSlotTraversalHost *host, CpuState *cpu,
    uint32_t *pc, long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

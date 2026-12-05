#ifndef LUFIA2_NAME_ENTRY_RETURN_H
#define LUFIA2_NAME_ENTRY_RETURN_H

#include "save_and_name_menu.h"

typedef struct NameEntryReturnHost {
    const DirectContinuationRuntime *timing;
    SaveMenuContinuation menu_wait;
    SaveMenuContinuation field_wait;
    SaveMenuContinuation counter_wait;
    bool (*resume_actor_record)(CpuState *, uint32_t *, long *, long,
        uint64_t *, uint64_t *, uint16_t, uint32_t);
    bool (*slot_reset_owned)(uint32_t, InterpPreOpcodeHook);
    bool (*scene_claim_owned)(uint32_t, InterpPreOpcodeHook);
} NameEntryReturnHost;

bool Lufia2ResumeNameEntryChoice(const NameEntryReturnHost *host, CpuState *cpu,
    uint32_t *pc, long *steps, long cap, uint64_t *write_epoch,
    uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeNameEntryFieldReturn(const NameEntryReturnHost *host, CpuState *cpu,
    uint32_t *pc, long *steps, long cap, uint64_t *write_epoch,
    uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeNameEntryParent(const NameEntryReturnHost *host, CpuState *cpu,
    uint32_t *pc, long *steps, long cap, uint64_t *write_epoch,
    uint64_t *dynamic_epoch, int *result);

#endif

#ifndef LUFIA2_SAVE_AND_NAME_MENU_H
#define LUFIA2_SAVE_AND_NAME_MENU_H

#include "direct_continuation_runtime.h"

typedef bool (*SaveMenuContinuation)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);

typedef struct SaveMenuWaits {
    bool (*save_hook)(uint32_t, InterpPreOpcodeHook);
    bool (*world_hook)(uint32_t, InterpPreOpcodeHook);
    SaveMenuContinuation resume_wait;
} SaveMenuWaits;

bool Lufia2SaveLayerCaller(const CpuState *cpu, uint16_t stack);
bool Lufia2ResumeSaveLayerReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const SaveMenuWaits *waits);
bool Lufia2ResumeNameEntryLayerReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    SaveMenuContinuation resume_name_counter);

#endif

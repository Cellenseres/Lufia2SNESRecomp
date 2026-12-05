#ifndef LUFIA2_MENU_FRAME_WAITS_H
#define LUFIA2_MENU_FRAME_WAITS_H

#include "direct_continuation_runtime.h"

typedef bool (*MenuFrameWaitOwned)(uint32_t, InterpPreOpcodeHook);
typedef bool (*MenuFrameWaitChild)(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);

typedef struct MenuFrameWaitHost {
    bool (*scheduler_ready)(CpuState *);
    bool (*has_hook)(uint32_t, MenuFrameWaitOwned);
    MenuFrameWaitOwned world_owned;
    MenuFrameWaitOwned save_owned;
} MenuFrameWaitHost;

typedef struct SpriteWaitReturnHost {
    MenuFrameWaitChild horizontal_slide;
    MenuFrameWaitChild vertical_slide;
    MenuFrameWaitChild countdown;
    MenuFrameWaitChild menu_input;
} SpriteWaitReturnHost;

bool Lufia2RunMenuWait(const MenuFrameWaitHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
void Lufia2RestoreWaitRegisters(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch);
bool Lufia2RunSpriteWaitReturn(const SpriteWaitReturnHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

typedef struct NameEntryCounterWaitHost {
    bool (*scheduler_ready)(CpuState *);
    MenuFrameWaitOwned world_owned;
    MenuFrameWaitChild frame_return;
} NameEntryCounterWaitHost;

typedef struct MenuFrameCountdownHost {
    DirectAccountedSpan poll;
    MenuFrameWaitChild sprite_frame;
    MenuFrameWaitChild menu_wait;
} MenuFrameCountdownHost;

bool Lufia2RunNameEntryCounterWait(const NameEntryCounterWaitHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeMenuFrameCountdown(const MenuFrameCountdownHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

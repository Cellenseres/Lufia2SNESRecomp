#ifndef LUFIA2_BATTLE_FRAME_RENDER_H
#define LUFIA2_BATTLE_FRAME_RENDER_H

#include "direct_continuation_runtime.h"

typedef struct BattleFrameRenderHost {
    DirectAccountedSpan run_sprite_batch;
    int (*run_wait_boundary)(Interp816 *, uint32_t, uint8_t);
    bool (*decision_owned)(uint32_t, InterpPreOpcodeHook);
    bool (*sprite_wait_owned)(uint32_t, InterpPreOpcodeHook);
    bool (*swirl_wait_owned)(uint32_t, InterpPreOpcodeHook);
} BattleFrameRenderHost;

bool Lufia2RunBattleSwirlFramePrefix(CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeBattleFrameSprites(const BattleFrameRenderHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeBattleSwirlRows(const BattleFrameRenderHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

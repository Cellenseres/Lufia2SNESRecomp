#ifndef LUFIA2_BATTLE_EFFECT_FRAME_H
#define LUFIA2_BATTLE_EFFECT_FRAME_H

#include "battle_upload_requests.h"

typedef struct BattleEffectFrameHost {
    const BattleUploadRequestsHost *upload_requests;
    bool (*bounce_ready)(void);
    int (*effect_call)(Interp816 *, uint32_t, uint8_t);
    BattleDisplayChild owner_upkeep;
    bool (*frame_upkeep)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *,
        uint16_t, uint32_t, uint8_t);
    bool (*counter_wait_owned)(uint32_t, InterpPreOpcodeHook);
} BattleEffectFrameHost;

bool Lufia2ResumeBattleEffectFrame(const BattleEffectFrameHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

bool Lufia2ResumeBattleActorPrelude(const BattleEffectFrameHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

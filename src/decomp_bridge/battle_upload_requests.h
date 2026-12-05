#ifndef LUFIA2_BATTLE_UPLOAD_REQUESTS_H
#define LUFIA2_BATTLE_UPLOAD_REQUESTS_H

#include "battle_display_continuation.h"

typedef struct BattleUploadRequestsHost {
    bool (*frame_return_owned)(uint32_t, InterpPreOpcodeHook);
    bool (*background_owned)(uint32_t, InterpPreOpcodeHook);
    bool (*command_input_owned)(uint32_t, InterpPreOpcodeHook);
    int (*display_opcode)(Interp816 *, uint32_t, uint8_t);
    Interp816WriteWordHandler write_word;
    BattleDisplayChild queue_rows;
} BattleUploadRequestsHost;

bool Lufia2RunBattleUploadRequests(const BattleUploadRequestsHost *host,
    CpuState *cpu, uint32_t *pc, long *steps, long cap, uint64_t *write_epoch,
    uint64_t *dynamic_epoch, int *result);
bool Lufia2RunBattleSpriteRefreshRequest(const BattleUploadRequestsHost *host,
    CpuState *cpu, uint32_t *pc, long *steps, long cap, uint64_t *write_epoch,
    uint64_t *dynamic_epoch, int *result);
bool Lufia2RunBattleBackgroundFlags(const BattleUploadRequestsHost *host,
    CpuState *cpu, uint32_t *pc, long *steps, long cap, uint64_t *write_epoch,
    uint64_t *dynamic_epoch, int *result);

#endif

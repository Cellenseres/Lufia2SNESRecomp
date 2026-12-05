#ifndef LUFIA2_BATTLE_TARGET_CONTINUATION_H
#define LUFIA2_BATTLE_TARGET_CONTINUATION_H

#include "direct_continuation_runtime.h"

typedef bool (*BattleTargetHookOwner)(uint32_t, InterpPreOpcodeHook);
typedef bool (*BattleTargetStep)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);
typedef bool (*BattleTargetUpkeep)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *,
    int *, uint16_t, uint32_t, uint8_t);

typedef struct BattleTargetFrameHost {
    BattleTargetStep queue_rows;
    BattleTargetUpkeep frame_upkeep;
    bool (*battle_input)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);
    BattleTargetHookOwner display_hook;
    BattleTargetHookOwner counter_hook;
} BattleTargetFrameHost;

typedef struct BattleTargetCursorHost {
    int (*frame_opcode)(Interp816 *, uint32_t, uint8_t);
    BattleTargetHookOwner cursor_hook;
    BattleTargetHookOwner input_hook;
    BattleTargetHookOwner marker_hook;
    BattleTargetStep display_upload;
    BattleTargetUpkeep frame_upkeep;
    BattleTargetHookOwner counter_hook;
} BattleTargetCursorHost;

bool Lufia2ResumeBattleTargetFrame(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const BattleTargetFrameHost *host);
bool Lufia2ResumeBattleTargetCursorTail(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const BattleTargetCursorHost *host);

#endif

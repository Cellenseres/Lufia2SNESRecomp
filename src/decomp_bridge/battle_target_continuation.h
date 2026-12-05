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

static inline bool Lufia2BattleTargetCursorResumeSite(uint32_t site) {
    return site == 0x81d5b8u || site == 0x81d5e3u || site == 0x81d603u || site == 0x81d7bbu;
}

static inline uint16_t Lufia2BattleTargetCursorFrameCaller(const CpuState *cpu, uint16_t stack) {
    if (!cpu->ram || stack < 0x1f00u || stack > 0x1ff6u)
        return 0u;
    const uint8_t *saved = cpu->ram + stack;
    if (saved[1] != 0x97u || saved[8] != 0xbfu || saved[9] != 0xcau ||
        lufia2_direct_continuation_runtime.owner_crossed(stack + 9u))
        return 0u;
    return saved[4] | (uint16_t)saved[5] << 8;
}

static inline bool Lufia2BattleTargetNameReturnSupported(uint16_t caller) {
    return caller == 0xcd92u || caller == 0xce60u || caller == 0xd003u;
}

static inline bool Lufia2BattleTargetNameFrameCaller(const CpuState *cpu, uint16_t stack) {
    return Lufia2BattleTargetNameReturnSupported(Lufia2BattleTargetCursorFrameCaller(cpu, stack));
}

bool Lufia2ResumeBattleTargetRecords(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result, BattleTargetHookOwner owns);
bool Lufia2ResumeBattleTargetFrame(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const BattleTargetFrameHost *host);
bool Lufia2ResumeBattleTargetCursorTail(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const BattleTargetCursorHost *host);

#endif

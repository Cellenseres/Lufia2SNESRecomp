#ifndef LUFIA2_BATTLE_RESULT_CONTINUATION_H
#define LUFIA2_BATTLE_RESULT_CONTINUATION_H

#include "direct_continuation_runtime.h"

typedef struct BattleResultHost {
    bool (*run_queue_rows)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);
    bool (*resume_upkeep)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *,
        int *, uint16_t, uint32_t, uint8_t);
    bool (*run_command_boundary)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *,
        uint8_t, uint32_t);
    bool (*sound_hook_owned)(uint32_t, InterpPreOpcodeHook);
    bool (*tilemap_hook_owned)(uint32_t, InterpPreOpcodeHook);
    DirectAccountedSpan music_cache_span;
} BattleResultHost;

static inline uint16_t Lufia2BattleAnimationWaitCaller(const CpuState *cpu, uint16_t stack, uint32_t site) {
    const bool deep_return = stack == 0x1fbeu;
    if (!cpu->ram || cpu->DB != 0x97u ||
        (!deep_return && (stack < 0x1fc1u || stack > 0x1fcdu)))
        return 0u;
    const uint8_t *saved = cpu->ram + stack;
    const uint16_t caller = saved[1] | (uint16_t)saved[2] << 8;
    const uint16_t script = saved[4] | (uint16_t)saved[5] << 8;
    if (deep_return) {
        if (site == 0x85e70du && caller == 0xe703u && (script == 0xe6d0u || script == 0xe6dbu || script == 0xe6eau))
            return caller;
        return site == 0x85e685u && caller == 0xe66au && (script == 0xe647u || script == 0xe64eu || script == 0xe655u)
            ? caller : 0u;
    }
    if (site == 0x85e70du) {
        if (caller == 0xe6f5u ||
            (caller == 0xe703u && (script == 0xe6d0u || script == 0xe6dbu || script == 0xe6eau)))
            return caller;
    }
    if (site == 0x85e685u) {
        if (caller == 0xe65cu || caller == 0xe6b9u ||
            (caller == 0xe66au && (script == 0xe647u || script == 0xe655u ||
                script == 0xe694u || script == 0xe69fu || script == 0xe6aeu)))
            return caller;
    }
    return 0u;
}

static inline bool Lufia2BattleResultEntry(uint32_t pc) {
    return pc == 0x81b001u || pc == 0x85e685u || pc == 0x85e70du || pc == 0x85e7bbu ||
        pc == 0x81de93u || pc == 0x81dea8u;
}

bool Lufia2ResumeBattleActionOwnerReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2RunBattleResultReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint8_t opcode);
bool Lufia2ResumeBattleResult(const BattleResultHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

bool Lufia2BattlePresentationFrameMatches(const CpuState *cpu, uint16_t stack);
bool Lufia2ResumeBattlePresentationReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

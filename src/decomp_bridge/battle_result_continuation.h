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

static inline bool Lufia2BattleResultEntry(uint32_t pc) {
    return pc == 0x85e7bbu || pc == 0x81de93u || pc == 0x81dea8u;
}

bool Lufia2RunBattleResultReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint8_t opcode);
bool Lufia2ResumeBattleResult(const BattleResultHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

bool Lufia2ResumeBattlePresentationReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

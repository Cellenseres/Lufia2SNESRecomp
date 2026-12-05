#ifndef LUFIA2_BATTLE_COMMAND_CONTINUATION_H
#define LUFIA2_BATTLE_COMMAND_CONTINUATION_H

#include "direct_continuation_runtime.h"

typedef bool (*BattleCommandHookOwner)(uint32_t, InterpPreOpcodeHook);
typedef bool (*BattleCommandContinuationStep)(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);

typedef struct BattleCommandContinuation {
    BattleCommandContinuationStep resume_presentation;
    bool (*resume_upkeep)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *,
        int *, uint16_t, uint32_t, uint8_t);
    BattleCommandContinuationStep run_queue_rows;
    bool (*run_tile_block)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *,
        int *, uint8_t, uint16_t);
    BattleCommandContinuationStep resume_command_draw;
    bool (*boundary_ready)(const CpuState *, uint32_t, unsigned, long, long, BattleCommandHookOwner);
    BattleCommandHookOwner owns_multiply;
    BattleCommandHookOwner owns_action_clear;
    BattleCommandHookOwner owns_turn_display;
    bool (*is_turn_refresh_site)(uint32_t);
} BattleCommandContinuation;

static inline bool Lufia2BattlePartyCommandCommitSite(uint32_t site) {
    return site == 0x81cd93u || site == 0x81ce61u || site == 0x81d004u;
}

bool Lufia2ResumeBattleCommandPhase(const BattleCommandContinuation *continuation,
    CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

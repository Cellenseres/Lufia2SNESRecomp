#ifndef LUFIA2_BATTLE_ROUND_OUTCOME_H
#define LUFIA2_BATTLE_ROUND_OUTCOME_H

#include "battle_result_continuation.h"

bool Lufia2ResumeBattleFrameStatusIcons(const BattleResultHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeBattleRoundOutcome(const BattleResultHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeBattleActionFinish(const BattleResultHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

#ifndef LUFIA2_BATTLE_ROUND_OUTCOME_H
#define LUFIA2_BATTLE_ROUND_OUTCOME_H

#include "battle_command_continuation.h"
#include "battle_prepared_display.h"
#include "battle_result_continuation.h"

bool Lufia2ResumeBattleFrameStatusIcons(const BattleResultHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeBattleRoundOutcome(const BattleResultHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeBattleActionFinish(const BattleResultHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

typedef struct BattleResultSchedulerHost {
    const BattleResultHost *result;
    const BattleCommandContinuation *command;
    const BattlePreparedDisplayHost *prepared_display;
    const BattleDisplayChildren *sprite_upload;
    bool (*resume_display_mode)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);
    bool resume_display_command;
} BattleResultSchedulerHost;

bool Lufia2RunBattleResultScheduler(const BattleResultSchedulerHost *host, uint32_t entry, CpuState *cpu,
    uint32_t *pc, long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

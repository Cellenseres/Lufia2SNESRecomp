#ifndef LUFIA2_BATTLE_FRAME_UPKEEP_H
#define LUFIA2_BATTLE_FRAME_UPKEEP_H

#include "battle_target_continuation.h"

typedef struct BattleFrameUpkeepHost {
    BattleTargetStep resume_owner;
    BattleTargetStep resume_status_icons;
    BattleTargetHookOwner decision_owned;
} BattleFrameUpkeepHost;

typedef struct BattleFrameLoopHost {
    BattleTargetUpkeep resume_upkeep;
    BattleTargetHookOwner counter_owned;
    bool (*resume_scheduler)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);
    BattleTargetStep queue_rows;
} BattleFrameLoopHost;

bool Lufia2ResumeBattleFrameUpkeep(const BattleFrameUpkeepHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint16_t stack, uint32_t return_address, uint8_t data_bank);
static inline bool Lufia2BattleRenderCountdownSite(uint32_t site) {
    return site == 0x81ac6bu || site == 0x81ace5u || site == 0x81ad36u;
}

bool Lufia2ResumeBattlePartyFrameWait(const BattleFrameLoopHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeBattlePreparedFrames(const BattleFrameLoopHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2BattleFadeCallerMatches(const CpuState *cpu, uint16_t stack, bool dimming);
bool Lufia2ResumeBattleFadeFrame(const BattleFrameLoopHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

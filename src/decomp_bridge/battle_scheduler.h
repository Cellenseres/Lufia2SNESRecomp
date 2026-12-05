#ifndef LUFIA2_BATTLE_SCHEDULER_H
#define LUFIA2_BATTLE_SCHEDULER_H

#include "battle_effect_presentation.h"
#include "battle_frame_render.h"
#include "battle_round_outcome.h"
#include "battle_target_continuation.h"

typedef bool (*BattleEffectSchedulerRoute)(const BattleEffectSchedulerHost *, CpuState *, uint32_t *,
    long *, uint64_t *, uint64_t *, int *);

typedef struct BattleSchedulerHost {
    BattleEffectSchedulerHost effects;
    BattleDisplayWaitHost display;
    BattleResultSchedulerHost result;
    const BattleFrameRenderHost *render;
    BattleEffectSchedulerRoute resume_target_toggle;
    BattleEffectSchedulerRoute resume_actor;
    BattleEffectSchedulerRoute resume_script;
    bool (*resume_target_cursor)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);
    bool (*resume_party_tiles)(CpuState *, uint32_t *, long *, uint64_t *, uint64_t *, int *);
    BattleTargetHookOwner target_record_owned;
} BattleSchedulerHost;

static inline bool Lufia2BattleSchedulerEntry(uint32_t entry) {
    return entry == 0x85ec9au || entry == 0x848d53u || (entry >= 0x808eefu && entry <= 0x808f92u);
}

bool Lufia2RunBattleScheduler(const BattleSchedulerHost *host, uint32_t entry, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

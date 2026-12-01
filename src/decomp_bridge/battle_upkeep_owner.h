#ifndef LUFIA2_DECOMP_BATTLE_UPKEEP_OWNER_H
#define LUFIA2_DECOMP_BATTLE_UPKEEP_OWNER_H

#include "native_call_owner.h"

#ifdef __cplusplus
extern "C" {
#endif

static inline bool Lufia2DecompBattleUpkeepEntry(uint32_t pc) {
    return pc == 0x85ec81u || pc == 0x85ec8bu;
}

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_UPKEEP_OWNER)
#include "interp816.h"

typedef enum BattleUpkeepOwnerFlow {
    BATTLE_UPKEEP_OWNER_DECLINED,
    BATTLE_UPKEEP_OWNER_CONTINUE,
    BATTLE_UPKEEP_OWNER_FINISHED,
} BattleUpkeepOwnerFlow;

static BattleUpkeepOwnerFlow RunNativeBattleUpkeepOwner(CpuState *, Interp816 *,
    uint32_t *, long *, uint64_t *, uint64_t *, long, bool, bool, int *);
#endif

bool Lufia2DecompBattleUpkeepCanResume(CpuState *cpu, uint32_t entry);
RecompReturn Lufia2DecompBattleUpkeepResume(
    CpuState *cpu, uint32_t entry, uint32_t *next_pc);

#ifdef __cplusplus
}
#endif
#endif

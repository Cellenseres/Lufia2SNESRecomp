#ifndef LUFIA2_BATTLE_TARGET_INPUT_H
#define LUFIA2_BATTLE_TARGET_INPUT_H

#include "battle_display_continuation.h"

typedef struct BattleTargetNameHost {
    bool (*name_owned)(uint32_t, InterpPreOpcodeHook);
    bool (*cursor_owned)(uint32_t, InterpPreOpcodeHook);
    BattleDisplayChild cursor_tail;
} BattleTargetNameHost;

bool Lufia2RunDirectBattleTargetNameByte(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch);
bool Lufia2RunBattleTargetInput(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2RunBattleTargetName(const BattleTargetNameHost *host, CpuState *cpu,
    uint32_t *pc, long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch,
    int *result);

#endif

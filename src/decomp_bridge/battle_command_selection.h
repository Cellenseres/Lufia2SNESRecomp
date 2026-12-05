#ifndef LUFIA2_BATTLE_COMMAND_SELECTION_H
#define LUFIA2_BATTLE_COMMAND_SELECTION_H

#include "battle_display_continuation.h"

bool Lufia2ResumeBattleCommandSelection(BattleDisplayChild draw, CpuState *cpu,
    uint32_t *pc, long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch,
    int *result);

#endif

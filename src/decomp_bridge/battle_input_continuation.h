#ifndef LUFIA2_BATTLE_INPUT_CONTINUATION_H
#define LUFIA2_BATTLE_INPUT_CONTINUATION_H

#include "battle_display_continuation.h"

typedef struct BattleInputHost {
    bool (*scheduler_ready)(CpuState *, uint32_t);
    bool (*frame_return_owned)(uint32_t, InterpPreOpcodeHook);
    bool (*slot_owned)(uint32_t, InterpPreOpcodeHook);
    bool (*begin_slot_owned)(uint32_t, InterpPreOpcodeHook);
    bool (*dispatch_owned)(uint32_t, InterpPreOpcodeHook);
    BattleDisplayChild run_slot_head;
    BattleDisplayChild run_effect_command;
} BattleInputHost;

bool Lufia2RunBattleInput(const BattleInputHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2RunBattleResultInput(CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

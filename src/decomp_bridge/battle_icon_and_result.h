#ifndef LUFIA2_BATTLE_ICON_AND_RESULT_H
#define LUFIA2_BATTLE_ICON_AND_RESULT_H

#include "cpu_state.h"
#include "snes/interp816.h"

int Lufia2DecompRunBattleStatusIcon(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunBattleActionResultFill(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count);

#endif

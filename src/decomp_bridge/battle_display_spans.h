#ifndef LUFIA2_BATTLE_DISPLAY_SPANS_H
#define LUFIA2_BATTLE_DISPLAY_SPANS_H

#include "cpu_state.h"
#include "snes/interp816.h"

int Lufia2DecompRunBattleEffectPopupSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunBattleEffectCallersSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunBattleTargetMotionSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunBattleTargetStateSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunBattlePartyStatusSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count, const uint64_t *deadline);

#endif

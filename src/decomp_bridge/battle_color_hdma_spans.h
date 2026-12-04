#ifndef LUFIA2_BATTLE_COLOR_HDMA_SPANS_H
#define LUFIA2_BATTLE_COLOR_HDMA_SPANS_H

#include "cpu_state.h"
#include "snes/interp816.h"

int Lufia2DecompRunBattleColorScale(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch,
    uint64_t write_epoch, long room, long *tail_steps);

int Lufia2DecompRunBattlePaletteCopy(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunWaveFrame(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch,
    uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunWaveHdmaFill(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, bool auto_quiescent,
    unsigned step_budget, long *tail_steps);

int Lufia2DecompRunBattleHdmaCallFrame(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

#endif

#ifndef LUFIA2_MENU_TEXT_POSITION_SPANS_H
#define LUFIA2_MENU_TEXT_POSITION_SPANS_H

#include "cpu_state.h"
#include "snes/interp816.h"

int Lufia2DecompRunMenuMark(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count);
int Lufia2DecompRunBank82Span(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count);
int Lufia2DecompRunWorldMenuIdle(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

#endif

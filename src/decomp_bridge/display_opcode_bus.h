#ifndef LUFIA2_DISPLAY_OPCODE_BUS_H
#define LUFIA2_DISPLAY_OPCODE_BUS_H

#include "native_span_bus.h"

extern uint32_t g_interp816_cur_pc;

static inline void FetchDisplayOpcode(Interp816 *registers, uint32_t pc) {
    const uint32_t address = (pc & 0xff0000u) | registers->pc++;
    (void)registers->read(registers->mem, address);
    g_interp816_cur_pc = pc;
}

static inline void BeginDisplayOpcode(Interp816 *registers, uint32_t pc) {
    registers->cyclesUsed = 0;
    FetchDisplayOpcode(registers, pc);
}

#endif

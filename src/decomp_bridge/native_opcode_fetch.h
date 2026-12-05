#ifndef LUFIA2_NATIVE_OPCODE_FETCH_H
#define LUFIA2_NATIVE_OPCODE_FETCH_H

#include "native_span_bus.h"

extern uint32_t g_interp816_cur_pc;

static inline void FetchNativeOpcode(Interp816 *registers, uint32_t pc) {
    const uint32_t address = (pc & 0xff0000u) | registers->pc++;
    (void)registers->read(registers->mem, address);
    g_interp816_cur_pc = pc;
}

static inline void BeginNativeOpcode(Interp816 *registers, uint32_t pc) {
    registers->cyclesUsed = 0;
    FetchNativeOpcode(registers, pc);
}

#endif

#ifndef LUFIA2_NATIVE_OPCODE_FETCH_H
#define LUFIA2_NATIVE_OPCODE_FETCH_H

#include "code_fetch.h"
#include "native_span_bus.h"

extern uint32_t g_interp816_cur_pc;

static inline void FetchNativeOpcode(Interp816 *registers, uint32_t pc) {
    const uint32_t address = (pc & 0xff0000u) | registers->pc++;
    Lufia2FetchCode(registers->mem, address, 1u);
    g_interp816_cur_pc = pc;
}

/* The opcode has been fetched; pc moves behind the operands. */
static inline void FetchNativeOperands(Interp816 *registers, unsigned length) {
    Lufia2FetchCode(registers->mem, ((uint32_t)registers->k << 16) | registers->pc, length);
    registers->pc += length;
}

static inline void BeginNativeOpcode(Interp816 *registers, uint32_t pc) {
    registers->cyclesUsed = 0;
    FetchNativeOpcode(registers, pc);
}

#endif

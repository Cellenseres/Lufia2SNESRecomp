#ifndef LUFIA2_CODE_FETCH_H
#define LUFIA2_CODE_FETCH_H

#include "cpu_state.h"

/* Native code already knows its instructions. A fetch only spends bus time and
 * leaves its last byte on the bus, so neither of these reads the cartridge.
 * pc and length have to end on a complete instruction or on its opcode. */
void Lufia2FetchCode(CpuState *cpu, uint32_t pc, unsigned length);

static inline uint8_t Lufia2FetchOpcode(CpuState *cpu, uint32_t pc) {
    Lufia2FetchCode(cpu, pc, 1u);
    return cpu->open_bus;
}

/* For callers that account the transfer themselves. Returns false outside known code. */
bool Lufia2LatchCode(CpuState *cpu, uint32_t pc, unsigned length);

#endif

#ifndef LUFIA2_PHASE_BOUNDARY_BUS_H
#define LUFIA2_PHASE_BOUNDARY_BUS_H

#include "buffer_span_bus.h"

typedef struct PhaseBoundary {
    uint32_t pc;
    uint8_t opcode;
    uint8_t length;
    uint8_t cycles;
    uint8_t modes;
} PhaseBoundary;

static inline const PhaseBoundary *FindPhaseBoundary(const PhaseBoundary *boundaries, unsigned count,
    const Interp816 *registers, uint32_t pc, uint8_t opcode) {
    const unsigned mode = registers->mf | ((unsigned)registers->xf << 1);
    for (unsigned index = 0; index < count; ++index) {
        const PhaseBoundary *boundary = &boundaries[index];
        if (boundary->pc == pc)
            return opcode == boundary->opcode && (boundary->modes & (1u << mode)) ? boundary : NULL;
    }
    return NULL;
}

typedef struct PhaseBoundaryBus {
    Interp816 *registers;
    uint32_t word_low;
    uint32_t word_high;
    uint8_t high_byte;
    bool high_pending;
    bool reuse_word_read;
} PhaseBoundaryBus;

static uint8_t PhaseBoundaryRead(void *context, uint32_t address) {
    PhaseBoundaryBus *bus = context;
    Interp816 *registers = bus->registers;
    if (bus->high_pending && address == bus->word_high) {
        bus->high_pending = false;
        return bus->high_byte;
    }
    if (address == bus->word_low && registers->read_word) {
        if (!bus->reuse_word_read)
            bus->word_low = UINT32_MAX;
        uint16_t value;
        if (registers->read_word(registers->mem, address, bus->word_high, &value)) {
            bus->high_byte = (uint8_t)(value >> 8);
            bus->high_pending = true;
            return (uint8_t)value;
        }
    }
    return registers->read(registers->mem, address);
}

static void PhaseBoundaryWrite(void *context, uint32_t address, uint8_t value) {
    PhaseBoundaryBus *bus = context;
    bus->registers->write(bus->registers->mem, address, value);
}

static inline void FetchPhaseOpcode(Interp816 *registers, uint32_t pc, unsigned length) {
    (void)registers->read(registers->mem, pc);
    g_interp816_cur_pc = pc;
    for (unsigned operand = 1; operand < length; ++operand)
        (void)registers->read(registers->mem, pc + operand);
}

static inline void StorePhaseState(Interp816 *registers, Lufia2CpuState *state,
                                   uint32_t next, uint8_t cycles) {
    state->direct_page = registers->dp;
    state->data_bank = registers->db;
    BufferSpanStoreState(registers, state, next, cycles);
}

#endif

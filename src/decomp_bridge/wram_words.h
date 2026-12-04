#ifndef LUFIA2_WRAM_WORDS_H
#define LUFIA2_WRAM_WORDS_H

#include "cpu_state.h"

static inline uint16_t Lufia2ReadWramWord(const CpuState *cpu, unsigned at) {
    return cpu->ram[at] | (uint16_t)cpu->ram[at + 1u] << 8;
}

static inline uint16_t Lufia2ReadDataBankWramWord(const CpuState *cpu, uint16_t at) {
    const unsigned bank = cpu->DB == 0x7fu ? 0x10000u : 0u;
    return cpu->ram[bank + at] | (uint16_t)cpu->ram[bank + (uint16_t)(at + 1u)] << 8;
}

#endif

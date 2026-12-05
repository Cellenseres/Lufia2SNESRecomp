#ifndef LUFIA2_DIRECT_ROM_TAIL_H
#define LUFIA2_DIRECT_ROM_TAIL_H

#include "direct_continuation_runtime.h"

typedef struct DirectRomStep {
    uint32_t site;
    uint32_t operand;
    uint8_t opcode, length, cycles;
    uint16_t required_wram_byte;
} DirectRomStep;

int Lufia2RunDirectRomStep(Interp816 *registers, uint32_t site, uint8_t opcode);
bool Lufia2RunDirectRomTail(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    const DirectRomStep *tail, unsigned count);

#endif

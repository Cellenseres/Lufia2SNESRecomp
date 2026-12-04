#ifndef LUFIA2_MINIGAME_TIMING_PHASE_H
#define LUFIA2_MINIGAME_TIMING_PHASE_H

#include <stddef.h>

#include "fixed_span_opcode.h"

typedef struct MinigameTimingPhase {
    uint16_t pc;
    uint16_t branch;
    uint16_t return_pc;
    uint8_t byte_mode;
    unsigned count;
    const FixedSpanOpcode *opcodes;
} MinigameTimingPhase;

static inline const MinigameTimingPhase *Lufia2FindMinigamePhase(
    const MinigameTimingPhase *phases, unsigned count, uint16_t pc) {
    unsigned first = 0u;
    unsigned end = count;
    while (first < end) {
        const unsigned middle = first + (end - first) / 2u;
        const MinigameTimingPhase *phase = &phases[middle];
        if (phase->pc < pc)
            first = middle + 1u;
        else if (phase->pc > pc)
            end = middle;
        else
            return phase;
    }
    return NULL;
}

#endif

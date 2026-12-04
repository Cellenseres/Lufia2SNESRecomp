#ifndef LUFIA2_MENU_PHASE_TIMING_H
#define LUFIA2_MENU_PHASE_TIMING_H

#include <stddef.h>

#include "fixed_span_opcode.h"

typedef struct MenuPhaseTiming {
    uint16_t pc;
    uint16_t branch;
    uint16_t return_pc;
    uint16_t first_opcode;
    uint8_t opcode_count;
    uint8_t byte_mode;
} MenuPhaseTiming;

static inline const MenuPhaseTiming *Lufia2FindMenuPhaseTiming(const MenuPhaseTiming *phases,
                                                               size_t count, uint16_t pc) {
    size_t first = 0u;
    size_t end = count;
    while (first < end) {
        const size_t middle = first + (end - first) / 2u;
        const MenuPhaseTiming *phase = phases + middle;
        if (pc == phase->pc)
            return phase;
        if (pc < phase->pc)
            end = middle;
        else
            first = middle + 1u;
    }
    return NULL;
}

#endif

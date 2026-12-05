#ifndef LUFIA2_MENU_DISPLAY_OPCODE_H
#define LUFIA2_MENU_DISPLAY_OPCODE_H

#include "direct_continuation_runtime.h"

static inline bool MenuDisplayOpcodeAllowed(const CpuState *cpu, uint8_t opcode, unsigned top) {
    if (opcode == 0xfcu || opcode == 0x40u)
        return false;
    if (opcode == 0x60u || opcode == 0x6bu) {
        const unsigned returned_stack = cpu->S + (opcode == 0x60u ? 2u : 3u);
        return returned_stack <= top &&
            !lufia2_direct_continuation_runtime.owner_crossed((uint16_t)returned_stack);
    }
    return true;
}

#endif

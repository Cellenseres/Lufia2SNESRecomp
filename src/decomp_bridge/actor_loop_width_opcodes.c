#include "native_loop_opcodes.h"

#include "native_continuation.h"
#include "native_span_bus.h"

int Lufia2DecompRunActorLoopWidthOpcode(
    Interp816 *registers, uint32_t pc, uint8_t opcode) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || \
    (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    return 0;
#endif
    uint8_t expected_opcode;
    unsigned length = 2u;
    switch (pc) {
    case 0x83a7b5u: expected_opcode = 0xe2u; break;
    case 0x83a7b7u: expected_opcode = 0x80u; break;
    case 0x83a7c0u: expected_opcode = 0xa6u; break;
    case 0x83a7c5u: expected_opcode = 0xc2u; break;
    case 0x83a7c7u: expected_opcode = 0xa2u; length = 3u; break;
    default: return 0;
    }
    const bool index_8_bit = opcode != 0xe2u && opcode != 0xa2u;
    if (opcode != expected_opcode || !registers->mf || registers->xf != index_8_bit)
        return 0;

    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(registers, pc, opcode, length, &offset))
        return 0;

    return Lufia2RunRecompiledStep(registers, pc);
}

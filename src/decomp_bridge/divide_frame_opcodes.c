#include "native_loop_opcodes.h"

#include "native_continuation.h"
#include "native_span_bus.h"

int Lufia2DecompRunDivideFrameOpcode(
    Interp816 *registers, uint32_t pc, uint8_t opcode) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || \
    (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    return 0;
#endif
    uint8_t expected_opcode;
    unsigned length;
    switch (pc) {
    case 0x808378u: expected_opcode = 0x08u; length = 1u; break;
    case 0x808379u: expected_opcode = 0xc2u; length = 2u; break;
    case 0x80837bu: expected_opcode = 0xa9u; length = 3u; break;
    case 0x80844eu: expected_opcode = 0x28u; length = 1u; break;
    default: return 0;
    }
    if (opcode != expected_opcode || registers->xf ||
        ((opcode == 0xa9u || opcode == 0x28u) && registers->mf))
        return 0;

    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(registers, pc, opcode, length, &offset))
        return 0;

    return Lufia2RunRecompiledStep(registers, pc);
}

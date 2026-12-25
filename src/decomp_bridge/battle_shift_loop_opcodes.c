#include "native_loop_opcodes.h"

#include "native_continuation.h"
#include "native_span_bus.h"

int Lufia2DecompRunBattleShiftLoopOpcode(
    Interp816 *registers, uint32_t pc, uint8_t opcode) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || \
    (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    return 0;
#endif
    uint8_t expected_opcode;
    unsigned length;
    switch (pc) {
    case 0x85ce08u: expected_opcode = 0x1au; length = 1u; break;
    case 0x85ce09u: expected_opcode = 0x4eu; length = 3u; break;
    case 0x85ce0cu: expected_opcode = 0x90u; length = 2u; break;
    default: return 0;
    }
    if (opcode != expected_opcode || !registers->mf || registers->xf)
        return 0;

    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(registers, pc, opcode, length, &offset))
        return 0;

    return Lufia2RunRecompiledStep(registers, pc);
}

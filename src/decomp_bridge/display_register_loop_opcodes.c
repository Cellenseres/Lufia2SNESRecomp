#include "display_opcode_spans.h"

#include "native_continuation.h"
#include "native_span_bus.h"

int Lufia2DecompRunDisplayRegisterLoopOpcode(
    Interp816 *registers, uint32_t pc, uint8_t opcode) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || \
    (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    return 0;
#endif
    uint8_t expected_opcode;
    unsigned length;
    switch (pc) {
    case 0x818633u: expected_opcode = 0xbeu; length = 3u; break;
    case 0x818636u: expected_opcode = 0x30u; length = 2u; break;
    case 0x818638u:
    case 0x81863cu: expected_opcode = 0xc8u; length = 1u; break;
    case 0x818639u: expected_opcode = 0xb9u; length = 3u; break;
    case 0x81863du: expected_opcode = 0x9du; length = 3u; break;
    case 0x818640u: expected_opcode = 0x80u; length = 2u; break;
    default: return 0;
    }
    if (opcode != expected_opcode || !registers->mf || !registers->xf)
        return 0;
    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(registers, pc, opcode, length, &offset))
        return 0;

    return Lufia2RunRecompiledStep(registers, pc);
}

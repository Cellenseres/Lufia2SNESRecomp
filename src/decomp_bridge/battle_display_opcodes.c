#include "display_opcode_spans.h"

#include "native_continuation.h"
#include "native_span_bus.h"

int Lufia2DecompRunBattleDisplayOpcode(
    Interp816 *registers, uint32_t pc, uint8_t opcode) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || \
    (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    return 0;
#endif
    bool load;
    switch (pc) {
    case 0x859bdeu:
    case 0x859be4u:
    case 0x859beau:
    case 0x859c0cu:
    case 0x859c12u:
    case 0x859c18u:
    case 0x859bf5u:
    case 0x859bfbu:
    case 0x859c01u:
        load = true;
        break;
    case 0x859be1u:
    case 0x859be7u:
    case 0x859bedu:
    case 0x859c0fu:
    case 0x859c15u:
    case 0x859c1bu:
    case 0x859bf8u:
    case 0x859bfeu:
    case 0x859c04u:
        load = false;
        break;
    default:
        return 0;
    }
    if (opcode != (load ? 0xa9u : 0x99u) || registers->mf || registers->xf)
        return 0;
    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(registers, pc, opcode, 3u, &offset))
        return 0;

    return Lufia2RunRecompiledStep(registers, pc);
}

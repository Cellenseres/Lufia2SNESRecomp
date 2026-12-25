#include "display_opcode_spans.h"

#include "native_continuation.h"
#include "native_span_bus.h"

int Lufia2DecompRunGaugeDataOpcode(Interp816 *registers, uint32_t pc, uint8_t opcode) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || \
    (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    return 0;
#endif
    uint8_t expected_opcode;
    switch (pc) {
    case 0x81e31cu: expected_opcode = 0xa9u; break;
    case 0x81e31fu: expected_opcode = 0xabu; break;
    case 0x81e31eu: expected_opcode = 0x48u; break;
    case 0x81e322u:
    case 0x81e326u:
    case 0x81e333u: expected_opcode = 0xa5u; break;
    case 0x81e328u:
    case 0x81e324u: expected_opcode = 0x85u; break;
    case 0x81e32eu: expected_opcode = 0xc9u; break;
    case 0x81e331u: expected_opcode = 0xf0u; break;
    case 0x81e335u: expected_opcode = 0xd0u; break;
    case 0x81e337u: expected_opcode = 0xe6u; break;
    default: return 0;
    }
    const bool push = expected_opcode == 0x48u;
    const bool compare = expected_opcode == 0xc9u;
    const bool pull_bank = expected_opcode == 0xabu;
    const bool load_byte = expected_opcode == 0xa9u;
    const bool increment = expected_opcode == 0xe6u;
    const bool accumulator_8_bit = push || pull_bank || load_byte;
    const unsigned length = push || pull_bank ? 1u : compare ? 3u : 2u;
    if (opcode != expected_opcode || registers->mf != accumulator_8_bit || registers->xf)
        return 0;
    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(registers, pc, opcode, length, &offset))
        return 0;

    return Lufia2RunRecompiledStep(registers, pc);
}

int Lufia2DecompRunGaugeLabelOpcode(
    Interp816 *registers, uint32_t pc, uint8_t opcode) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || \
    (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    return 0;
#endif
    uint8_t expected_opcode;
    unsigned length;
    switch (pc) {
    case 0x81e2afu: expected_opcode = 0xa5u; length = 2u; break;
    case 0x81e2b8u: expected_opcode = 0xa9u; length = 2u; break;
    case 0x81e2b1u:
    case 0x81e2b5u:
    case 0x81e2bau:
    case 0x81e2bdu: expected_opcode = 0x99u; length = 3u; break;
    case 0x81e2b4u: expected_opcode = 0x1au; length = 1u; break;
    case 0x81e2c0u:
    case 0x81e2c1u:
    case 0x81e2c2u:
    case 0x81e2c3u:
    case 0x81e2c4u:
    case 0x81e2c5u: expected_opcode = 0x88u; length = 1u; break;
    case 0x81e2c6u: expected_opcode = 0x80u; length = 2u; break;
    default: return 0;
    }
    if (opcode != expected_opcode || !registers->mf || registers->xf)
        return 0;
    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(registers, pc, opcode, length, &offset))
        return 0;

    return Lufia2RunRecompiledStep(registers, pc);
}

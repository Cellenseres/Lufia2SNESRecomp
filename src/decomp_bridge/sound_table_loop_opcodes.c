#include "native_loop_opcodes.h"

#include "native_continuation.h"
#include "native_span_bus.h"

int Lufia2DecompRunSoundTableLoopOpcode(
    Interp816 *registers, uint32_t pc, uint8_t opcode) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || \
    (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    return 0;
#endif
    uint8_t expected_opcode;
    switch (pc) {
    case 0x80972bu: expected_opcode = 0x48u; break;
    case 0x80972fu: expected_opcode = 0x68u; break;
    case 0x809730u: expected_opcode = 0x1au; break;
    case 0x809731u: expected_opcode = 0xcau; break;
    case 0x809732u: expected_opcode = 0xd0u; break;
    default: return 0;
    }
    if (opcode != expected_opcode || !registers->mf || registers->xf)
        return 0;

    const unsigned length = opcode == 0xd0u ? 2u : 1u;
    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(registers, pc, opcode, length, &offset))
        return 0;

    return Lufia2RunRecompiledStep(registers, pc);
}

int Lufia2DecompRunSoundCpuReturnOpcode(
    Interp816 *registers, uint32_t pc, uint8_t opcode) {
    uint8_t expected_opcode;
    switch (pc) {
    case 0x8098a0u: expected_opcode = 0xabu; break;
    case 0x8098a1u: expected_opcode = 0x28u; break;
    case 0x8098a2u: expected_opcode = 0x7au; break;
    case 0x8098a3u: expected_opcode = 0xfau; break;
    default: return 0;
    }
    if (opcode != expected_opcode || !registers->mf || registers->xf)
        return 0;
    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(registers, pc, opcode, 1u, &offset))
        return 0;

    return Lufia2RunRecompiledStep(registers, pc);
}

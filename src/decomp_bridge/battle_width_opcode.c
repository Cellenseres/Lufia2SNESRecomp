#include "menu_command_opcodes.h"

#include "native_continuation.h"
#include "native_span_bus.h"
#include "rom_code_guard.h"

int Lufia2DecompRunBattleWidthOpcode(
    Interp816 *registers, uint32_t pc, uint8_t opcode) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || \
    (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    return 0;
#endif
    const bool narrow = pc == 0x818b49u;
    if ((!narrow && pc != 0x818b43u && pc != 0x81e320u) ||
        opcode != (narrow ? 0xe2u : 0xc2u) ||
        registers->mf == narrow || registers->xf)
        return 0;

    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 2u, &offset);
    if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 0x20u))
        return 0;

    return Lufia2RunRecompiledStep(registers, pc);
}

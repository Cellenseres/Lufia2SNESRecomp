#include "battle_status_branch.h"

#include "native_continuation.h"
#include "native_span_bus.h"
#include "rom_code_guard.h"

int Lufia2DecompRunBattleStatusBranch(Interp816 *registers, uint8_t opcode) {
    const uint32_t pc = 0x81e535u;
    if (opcode != 0x80u || registers->mf || registers->xf)
        return 0;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 2u, &offset);
    if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 0xf6u))
        return 0;

    return Lufia2RunRecompiledStep(registers, pc);
}

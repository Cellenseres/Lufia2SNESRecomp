#include "battle_status_branch.h"

#include "native_opcode_fetch.h"
#include "rom_code_guard.h"

int Lufia2DecompRunBattleStatusBranch(Interp816 *registers, uint8_t opcode) {
    const uint32_t pc = 0x81e535u;
    if (opcode != 0x80u || registers->mf || registers->xf)
        return 0;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 2u, &offset);
    if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 0xf6u))
        return 0;

    FetchNativeOpcode(registers, pc);
    registers->cyclesUsed = 3;
    const uint8_t displacement = registers->read(registers->mem, 0x810000u | registers->pc++);
    registers->pc = (uint16_t)(registers->pc + displacement - 256u);
    return registers->cyclesUsed;
}

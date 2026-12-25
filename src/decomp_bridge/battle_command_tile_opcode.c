#include "battle_command_tile_opcode.h"

#include "native_opcode_fetch.h"

#include "lufia2/battle_command_steps.h"
#include "rom_code_guard.h"

int Lufia2DecompRunCommandTileCall(Interp816 *registers, uint8_t opcode) {
    const uint32_t pc = 0x81cbafu;
    if (opcode != 0x20u || !registers->mf || registers->xf ||
        registers->sp < 0x1f00u || registers->sp > 0x1fffu)
        return 0;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 3u, &offset);
    if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 0x58u) || Lufia2CodeByteDiffers(cart, offset + 2u, 0xbeu))
        return 0;

    FetchNativeOpcode(registers, pc);
    (void)registers->read(registers->mem, 0x810000u | registers->pc++);
    (void)registers->read(registers->mem, 0x810000u | registers->pc++);

    const Lufia2Memory memory = {NULL, registers->write, registers->mem, NULL, NULL};
    Lufia2CpuState state = {0};
    state.program_bank = registers->k;
    state.stack = registers->sp;
    state.accumulator_is_8_bit = registers->mf;
    state.index_is_8_bit = registers->xf;
    const Lufia2ExecutionResult result = Lufia2BattleCommandCallStep(&memory, &state, pc);
    registers->sp = state.stack;
    registers->pc = (uint16_t)result.pc;
    registers->cyclesUsed = 6;
    return registers->cyclesUsed;
}

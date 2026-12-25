#include "battle_effect_opcodes.h"

#include "native_opcode_fetch.h"

#include "lufia2/battle_effect_slot_steps.h"
#include "rom_code_guard.h"

int Lufia2DecompRunEffectCommandStep(
    Interp816 *registers, uint32_t pc, uint8_t opcode) {
    unsigned fetched, cycles;
    uint8_t operand;
    switch (pc) {
    case 0x818aa4u:
    case 0x818b15u:
        if (opcode != 0xfcu)
            return 0;
        fetched = 3u;
        cycles = 8u;
        operand = 0x5cu;
        break;
    case 0x818aa7u:
    case 0x818b18u:
        if (opcode != 0x80u)
            return 0;
        fetched = 2u;
        cycles = 3u;
        operand = pc == 0x818aa7u ? 0xecu : 0xeeu;
        break;
    case 0x818aa9u:
    case 0x818b1au:
        if (opcode != 0xabu)
            return 0;
        fetched = 1u;
        cycles = 4u;
        operand = 0u;
        break;
    default:
        return 0;
    }
    if (!registers->mf || registers->xf)
        return 0;
    /* Hardware words use the SDK atomic bus; stay on the ROM command table. */
    if (opcode == 0xfcu && (registers->x > 0x1feu || (registers->x & 1u)))
        return 0;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, fetched, &offset);
    if (!cart ||
        (fetched >= 2u && Lufia2CodeByteDiffers(cart, offset + 1u, operand)) ||
        (fetched == 3u && Lufia2CodeByteDiffers(cart, offset + 2u, 0x8cu)))
        return 0;

    (void)registers->read(registers->mem, pc);
    g_interp816_cur_pc = pc;
    for (unsigned byte = 1u; byte < fetched; ++byte)
        (void)registers->read(registers->mem, pc + byte);
    Lufia2CpuState state = {0};
    state.stack = registers->sp;
    state.program_bank = registers->k;
    state.x = registers->x;
    state.accumulator_is_8_bit = registers->mf;
    state.index_is_8_bit = registers->xf;
    const Lufia2Memory memory = {registers->read, registers->write, registers->mem, NULL, NULL};
    const Lufia2ExecutionResult result = opcode == 0xfcu
        ? Lufia2BattleEffectCallCommandStep(&memory, &state, pc)
        : Lufia2BattleEffectResumeCommandStep(&memory, &state, pc);
    registers->sp = state.stack;
    registers->pc = (uint16_t)result.pc;
    if (opcode == 0xabu) {
        registers->db = state.data_bank;
        registers->n = state.negative;
        registers->z = state.zero;
    }
    registers->cyclesUsed = cycles;
    return (int)cycles;
}

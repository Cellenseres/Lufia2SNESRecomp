#include "native_opcode_fetch.h"

#include "cpu_state.h"
#include "plain_rom_cart.h"

int Lufia2DecompRunDirectCallWithWidths(
    Interp816 *registers, uint32_t pc, uint8_t opcode, uint32_t target,
    bool long_call, bool accumulator_8_bit, bool index_8_bit) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || \
    (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    return 0;
#endif
    if (opcode != (long_call ? 0x22u : 0x20u) ||
        registers->k != (pc >> 16) || registers->pc != (uint16_t)pc ||
        registers->e || registers->mf != accumulator_8_bit || registers->xf != index_8_bit ||
        registers->waiting || registers->stopped ||
        registers->nmiWanted || registers->irqWanted ||
        registers->sp < 0x1f00u || registers->sp > 0x1fffu)
        return 0;

    const Cart *cart = Lufia2PlainLoRomCart();
    const uint32_t offset = ((pc >> 16) & 0x7fu) * 0x8000u + (pc & 0x7fffu);
    const unsigned length = long_call ? 4u : 3u;
    if (!cart || cart->romSize < offset + length ||
        cart->rom[offset] != opcode ||
        cart->rom[offset + 1u] != (uint8_t)target ||
        cart->rom[offset + 2u] != (uint8_t)(target >> 8) ||
        (long_call && cart->rom[offset + 3u] != (uint8_t)(target >> 16)))
        return 0;

    BeginNativeOpcode(registers, pc);
    registers->cyclesUsed = long_call ? 8u : 6u;
    for (unsigned i = 1u; i < length; ++i)
        (void)registers->read(registers->mem, (pc & 0xff0000u) | registers->pc++);

    const uint16_t pushed_pc = (uint16_t)(registers->pc - 1u);
    if (long_call) {
        registers->write(registers->mem, registers->sp, registers->k);
        --registers->sp;
    }
    registers->write(registers->mem, registers->sp, (uint8_t)(pushed_pc >> 8));
    --registers->sp;
    registers->write(registers->mem, registers->sp, (uint8_t)pushed_pc);
    --registers->sp;
    registers->pc = (uint16_t)target;
    registers->k = (uint8_t)(target >> 16);
    return registers->cyclesUsed;
}

int Lufia2DecompRunReturn(
    Interp816 *registers, uint32_t pc, uint8_t opcode, bool long_return,
    bool accumulator_8_bit, bool allow_index_8_bit) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || \
    (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    return 0;
#endif
    if (opcode != (long_return ? 0x6bu : 0x60u) || registers->k != (pc >> 16) || registers->pc != (uint16_t)pc ||
        registers->e || registers->mf != accumulator_8_bit || (registers->xf && !allow_index_8_bit) ||
        registers->waiting || registers->stopped ||
        registers->nmiWanted || registers->irqWanted ||
        registers->sp < 0x1f00u || registers->sp > (long_return ? 0x1ffcu : 0x1ffdu))
        return 0;

    const Cart *cart = Lufia2PlainLoRomCart();
    if (!cart)
        return 0;
    const uint16_t address = (uint16_t)pc;
    if (address >= 0x8000u) {
        const uint32_t offset = ((pc >> 16) & 0x7fu) * 0x8000u + (address & 0x7fffu);
        if (cart->romSize <= offset || cart->rom[offset] != opcode)
            return 0;
    } else {
        const CpuState *cpu = registers->mem;
        const unsigned bank = pc >> 16;
        if (long_return || address >= 0x2000u || bank < 0x80u || bank > 0xbfu ||
            !cpu || !cpu->ram || cpu->ram[address] != opcode)
            return 0;
    }

    BeginNativeOpcode(registers, pc);
    registers->cyclesUsed = 6;
    const uint16_t low = registers->read(registers->mem, ++registers->sp);
    const uint16_t high = registers->read(registers->mem, ++registers->sp);
    registers->pc = (uint16_t)((low | (high << 8)) + 1u);
    if (long_return)
        registers->k = registers->read(registers->mem, ++registers->sp);
    return registers->cyclesUsed;
}

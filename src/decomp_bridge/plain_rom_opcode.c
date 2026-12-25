#include "native_span_bus.h"

#include "native_continuation.h"
#include "plain_rom_cart.h"

bool Lufia2NativeCallReaches(uint32_t site, uint32_t target) {
    size_t first = 0u;
    size_t end = lufia2_native_program->call_count;
    while (first < end) {
        const size_t middle = first + (end - first) / 2u;
        if (lufia2_native_program->calls[middle].site < site)
            first = middle + 1u;
        else
            end = middle;
    }
    return first < lufia2_native_program->call_count && lufia2_native_program->calls[first].site == site &&
        lufia2_native_program->calls[first].target == target;
}

const Cart *Lufia2DecompPlainRomOpcode(const Interp816 *registers, uint32_t pc,
    uint8_t opcode, unsigned length, unsigned *rom_offset) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || \
    (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    return NULL;
#endif
    const unsigned bank = pc >> 16;
    const unsigned address = pc & 0xffffu;
    if (bank < 0x80u || bank > 0xbfu ||
        address < 0x8000u || address + length > 0x10000u || registers->k != bank ||
        registers->pc != address || registers->e || registers->waiting ||
        registers->stopped || registers->nmiWanted || registers->irqWanted)
        return NULL;

    if (!g_snes || !g_snes->cart)
        return NULL;
    const Cart *cart = Lufia2PlainLoRomCart();
    *rom_offset = (bank & 0x7fu) * 0x8000u + (address & 0x7fffu);
    uint8_t known_opcode;
    if (!cart || cart->romSize < *rom_offset + length ||
        !Lufia2FindNativeOpcode(registers->mem, pc, &known_opcode) || known_opcode != opcode)
        return NULL;

    return cart;
}

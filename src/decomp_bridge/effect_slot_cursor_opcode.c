#include "menu_command_opcodes.h"

#include "native_continuation.h"
#include "native_span_bus.h"
#include "rom_code_guard.h"

/* The whole cursor hook runs first; partial steps keep frame events observable. */
int Lufia2DecompRunEffectSlotCursorOpcode(Interp816 *registers, uint32_t pc, uint8_t opcode) {
    const bool actors = pc >= 0x818b1bu && pc < 0x818b25u;
    const uint32_t entry = actors ? 0x818b1bu : 0x818aaau;
    if (pc < entry || pc >= entry + 10u || registers->e || registers->xf)
        return 0;
    const unsigned position = pc - entry;
    static const uint8_t opcodes[] = {0xc2u, 0u, 0x98u, 0x18u, 0x69u, 0u, 0u, 0xa8u, 0xe2u, 0u};
    if (!opcodes[position] || opcode != opcodes[position] ||
        (position != 0u && position != 8u && registers->mf))
        return 0;
    const unsigned length = position == 4u ? 3u : position == 0u || position == 8u ? 2u : 1u;
    const unsigned cycles = length == 1u ? 2u : 3u;
    const uint16_t stride = actors ? 45u : 44u;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, length, &offset);
    if (!cart || (length == 2u && Lufia2CodeByteDiffers(cart, offset + 1u, 0x20u)) ||
        (length == 3u && (Lufia2CodeByteDiffers(cart, offset + 1u, stride) || Lufia2CodeByteDiffers(cart, offset + 2u, 0u))))
        return 0;

    return Lufia2RunRecompiledStep(registers, pc);
}

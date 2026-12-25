#include "scene_opcode_spans.h"

#include "native_continuation.h"
#include "native_span_bus.h"
#include "rom_code_guard.h"

int Lufia2DecompRunSceneLoopOpcode(Interp816 *registers, uint32_t pc, uint8_t opcode) {
    const bool decrement = pc == 0x83a6c4u;
    const bool store_slot = pc == 0x83a68cu;
    if ((!decrement && !store_slot && pc != 0x83a6c5u) ||
        opcode != (decrement ? 0xcau : store_slot ? 0x86u : 0x10u) ||
        (store_slot && registers->dp != 0u) || !registers->mf || !registers->xf)
        return 0;

    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode,
        decrement ? 1u : 2u, &offset);
    if (!cart || (!decrement && Lufia2CodeByteDiffers(cart, offset + 1u, (store_slot ? 0xa7u : 0xc5u))))
        return 0;

    return Lufia2RunRecompiledStep(registers, pc);
}

int Lufia2DecompRunWorldSceneGateOpcode(
    Interp816 *registers, uint32_t pc, uint8_t opcode) {
    uint8_t expected_opcode;
    unsigned length = 2u;
    switch (pc) {
    case 0x869e17u: expected_opcode = 0xa6u; break;
    case 0x869e19u: expected_opcode = 0xe0u; length = 3u; break;
    case 0x869e1cu: expected_opcode = 0xd0u; break;
    case 0x869e21u: expected_opcode = 0xadu; length = 3u; break;
    case 0x869e24u: expected_opcode = 0x30u; break;
    case 0x869e38u: expected_opcode = 0x80u; break;
    default: return 0;
    }
    if (opcode != expected_opcode || !registers->mf || registers->xf)
        return 0;

    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(registers, pc, opcode, length, &offset))
        return 0;

    return Lufia2RunRecompiledStep(registers, pc);
}

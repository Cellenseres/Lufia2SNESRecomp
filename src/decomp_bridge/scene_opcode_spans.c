#include "scene_opcode_spans.h"

#include "native_opcode_fetch.h"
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

    FetchNativeOpcode(registers, pc);
    registers->cyclesUsed = 2;
    if (decrement) {
        registers->x = (uint8_t)(registers->x - 1u);
        registers->z = registers->x == 0;
        registers->n = (registers->x & 0x80u) != 0;
    } else if (store_slot) {
        const uint8_t address = registers->read(registers->mem, 0x830000u | registers->pc++);
        registers->cyclesUsed = 3;
        registers->write(registers->mem, address, (uint8_t)registers->x);
    } else {
        const uint8_t displacement = registers->read(registers->mem, 0x830000u | registers->pc++);
        if (!registers->n) {
            registers->pc = (uint16_t)(registers->pc + displacement - 256u);
            ++registers->cyclesUsed;
        }
    }
    return registers->cyclesUsed;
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

    BeginNativeOpcode(registers, pc);
    if (opcode == 0xd0u || opcode == 0x30u || opcode == 0x80u) {
        const bool unconditional = opcode == 0x80u;
        registers->cyclesUsed = unconditional ? 3 : 2;
        const int8_t displacement = (int8_t)registers->read(registers->mem, 0x860000u | registers->pc++);
        if (unconditional || (opcode == 0xd0u ? !registers->z : registers->n)) {
            registers->pc = (uint16_t)(registers->pc + displacement);
            registers->cyclesUsed += !unconditional;
        }
        return registers->cyclesUsed;
    }

    if (opcode == 0xadu) {
        registers->cyclesUsed = 4;
        const uint8_t low = registers->read(registers->mem, 0x860000u | registers->pc++);
        const uint8_t high = registers->read(registers->mem, 0x860000u | registers->pc++);
        const uint32_t address = ((uint32_t)registers->db << 16) | ((uint16_t)high << 8) | low;
        const uint8_t value = registers->read(registers->mem, address);
        Lufia2DecompApplyOperand(registers, 0xa9u, value, true);
        return registers->cyclesUsed;
    }

    const bool compare = opcode == 0xe0u;
    uint32_t low_address, high_address;
    if (compare) {
        low_address = 0x860000u | registers->pc++;
        high_address = 0x860000u | registers->pc++;
        registers->cyclesUsed = 3;
    } else {
        registers->cyclesUsed = 3;
        const uint8_t operand = registers->read(registers->mem, 0x860000u | registers->pc++);
        low_address = (uint16_t)(registers->dp + operand);
        high_address = (uint16_t)(low_address + 1u);
        registers->cyclesUsed = 4 + ((registers->dp & 0xffu) != 0u);
    }

    const uint16_t value = Lufia2DecompReadData(registers, low_address, high_address, true);
    Lufia2DecompApplyOperand(registers, compare ? 0xe0u : 0xa2u, value, false);
    return registers->cyclesUsed;
}

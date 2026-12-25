#include "menu_command_opcodes.h"

#include "native_opcode_fetch.h"
#include "rom_code_guard.h"

int Lufia2DecompRunMenuOpcode(
    Interp816 *registers, uint32_t pc, uint8_t opcode) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || \
    (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    return 0;
#endif
    uint8_t expected_opcode;
    unsigned length;
    uint32_t expected_operand;
    switch (pc) {
    case 0x81cb96u:
        expected_opcode = 0xa2u;
        length = 3u;
        expected_operand = 0u;
        break;
    case 0x81cbe7u:
    case 0x81cce2u:
        expected_opcode = 0xa9u;
        length = 2u;
        expected_operand = 0xffu;
        break;
    case 0x81cbe9u:
    case 0x81cce4u:
        expected_opcode = 0x8fu;
        length = 4u;
        expected_operand = 0x12f3u;
        break;
    case 0x82ea4cu:
        expected_opcode = 0xa9u;
        length = 2u;
        expected_operand = 0u;
        break;
    case 0x82ea4eu:
        expected_opcode = 0x80u;
        length = 2u;
        expected_operand = 0xedu;
        break;
    case 0x82ea81u:
        expected_opcode = 0x4cu;
        length = 3u;
        expected_operand = 0xea4cu;
        break;
    case 0x82eb9fu:
        expected_opcode = 0xc9u;
        length = 2u;
        expected_operand = 0x08u;
        break;
    case 0x82eba1u:
        expected_opcode = 0xf0u;
        length = 2u;
        expected_operand = 0x36u;
        break;
    case 0x82eba3u:
        expected_opcode = 0xc9u;
        length = 2u;
        expected_operand = 0x02u;
        break;
    case 0x82eba5u:
        expected_opcode = 0xf0u;
        length = 2u;
        expected_operand = 0x0cu;
        break;
    case 0x82eba7u:
        expected_opcode = 0xc9u;
        length = 2u;
        expected_operand = 0x03u;
        break;
    case 0x82eba9u:
        expected_opcode = 0xf0u;
        length = 2u;
        expected_operand = 0x3bu;
        break;
    case 0x82ebabu:
        expected_opcode = 0xa9u;
        length = 2u;
        expected_operand = 0x00u;
        break;
    case 0x82ebadu:
        expected_opcode = 0x80u;
        length = 2u;
        expected_operand = 0xedu;
        break;
    default:
        return 0;
    }
    if (opcode != expected_opcode || !registers->mf || registers->xf)
        return 0;

    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, length, &offset);
    if (!cart)
        return 0;
    const uint32_t bank = pc & 0xff0000u;
    for (unsigned i = 1; i < length; ++i)
        if (Lufia2CodeByteDiffers(cart, offset + i, (uint8_t)(expected_operand >> (8u * (i - 1u)))))
            return 0;

    BeginNativeOpcode(registers, pc);
    registers->cyclesUsed = opcode == 0x8fu ? 5 : opcode == 0x80u ? 3 : length;
    if (opcode == 0x80u || opcode == 0xf0u) {
        const int8_t displacement = (int8_t)registers->read(registers->mem, bank | registers->pc++);
        if (opcode == 0x80u || registers->z) {
            registers->pc = (uint16_t)(registers->pc + displacement);
            registers->cyclesUsed += opcode == 0xf0u;
        }
        return registers->cyclesUsed;
    }
    if (opcode == 0xa2u) {
        const uint32_t low_address = bank | registers->pc++;
        const uint32_t high_address = bank | registers->pc++;
        const uint16_t value = Lufia2DecompReadData(registers, low_address, high_address, true);
        Lufia2DecompApplyOperand(registers, opcode, value, false);
        return registers->cyclesUsed;
    }
    uint32_t operand = 0u;
    for (unsigned i = 1; i < length; ++i) {
        const uint8_t byte = registers->read(registers->mem, bank | registers->pc++);
        operand |= (uint32_t)byte << (8u * (i - 1u));
    }
    if (opcode == 0xa9u || opcode == 0xc9u) {
        Lufia2DecompApplyOperand(registers, opcode, (uint8_t)operand, true);
    } else if (opcode == 0x4cu) {
        registers->pc = (uint16_t)operand;
    } else {
        registers->write(registers->mem, operand, (uint8_t)registers->a);
    }
    return registers->cyclesUsed;
}

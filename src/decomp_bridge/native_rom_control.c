#include "native_rom_control.h"

#include "native_span_support.h"
#include "native_continuation.h"
#include "plain_rom_cart.h"

#if defined(_MSC_VER)
#define LUFIA2_ROM_NOINLINE __declspec(noinline)
#elif defined(__GNUC__)
#define LUFIA2_ROM_NOINLINE __attribute__((noinline))
#else
#define LUFIA2_ROM_NOINLINE
#endif

extern uint32_t g_interp816_cur_pc;

static LUFIA2_ROM_NOINLINE uint16_t Lufia2DecompAddSubtract(Interp816 *registers, uint16_t accumulator,
    uint16_t operand, uint16_t mask, unsigned sign, bool subtract) {
    if (subtract)
        operand ^= mask;

    int sum = accumulator + operand + registers->c;
    if (registers->d) {
        sum = registers->c;
        for (unsigned shift = 0u; shift < (sign == 0x80u ? 4u : 12u); shift += 4u) {
            const unsigned digit = 0xfu << shift;
            const unsigned carry = 0x10u << shift;
            const unsigned correction = 6u << shift;
            sum += (accumulator & digit) + (operand & digit);
            if (subtract) {
                if (sum < (int)carry)
                    sum = (unsigned)(sum - (int)correction) & (carry - 1u);
            } else if (sum > (int)(carry - correction - 1u)) {
                sum = ((sum + correction) & (carry - 1u)) | carry;
            }
        }
        const unsigned top_digit = sign | (sign >> 1) | (sign >> 2) | (sign >> 3);
        sum += (accumulator & top_digit) + (operand & top_digit);
    }

    registers->v = ((accumulator ^ operand) & sign) == 0u &&
                   ((operand ^ (unsigned)sum) & sign) != 0u;
    if (registers->d) {
        const int correction = (int)(sign >> 3) * 6;
        if (subtract ? sum <= mask : sum > mask - correction)
            sum += subtract ? -correction : correction;
    }
    registers->c = sum > mask;
    return (uint16_t)sum & mask;
}

void Lufia2DecompApplyOperand(Interp816 *registers, uint8_t opcode,
    uint16_t value, bool byte_operand) {
    const uint16_t mask = byte_operand ? 0xffu : 0xffffu;
    const uint16_t accumulator = registers->a & mask;
    uint16_t result = value;
    switch (opcode) {
    case 0x89u:
        registers->z = (accumulator & value) == 0u;
        return;
    case 0xc9u: case 0xc0u: case 0xe0u: {
        const uint16_t source = (opcode == 0xe0u ? registers->x :
            opcode == 0xc0u ? registers->y : accumulator) & mask;
        registers->c = source >= value;
        result = (uint16_t)(source - value) & mask;
        break;
    }
    case 0x69u: case 0xe9u:
        result = Lufia2DecompAddSubtract(registers, accumulator, value, mask,
            byte_operand ? 0x80u : 0x8000u, opcode == 0xe9u);
        registers->a = (registers->a & ~mask) | result;
        break;
    case 0x09u: case 0x29u: case 0x49u:
        result = opcode == 0x09u ? accumulator | value :
            opcode == 0x29u ? accumulator & value : accumulator ^ value;
        registers->a = (registers->a & ~mask) | result;
        break;
    case 0xa9u:
        registers->a = (registers->a & ~mask) | result;
        break;
    case 0xa2u:
        registers->x = result;
        break;
    default:
        registers->y = result;
        break;
    }
    registers->z = result == 0u;
    registers->n = (result & (byte_operand ? 0x80u : 0x8000u)) != 0u;
}

uint16_t Lufia2DecompReadData(Interp816 *registers, uint32_t low, uint32_t high, bool wide) {
    if (!wide)
        return registers->read(registers->mem, low);
    uint16_t value;
    if (registers->read_word && registers->read_word(registers->mem, low, high, &value))
        return value;
    const uint8_t low_byte = registers->read(registers->mem, low);
    return low_byte | ((uint16_t)registers->read(registers->mem, high) << 8);
}

void Lufia2DecompWriteData(Interp816 *registers, uint32_t low, uint32_t high,
    uint16_t value, bool wide) {
    if (wide && registers->write_word &&
        registers->write_word(registers->mem, low, high, value, false))
        return;
    registers->write(registers->mem, low, (uint8_t)value);
    if (wide)
        registers->write(registers->mem, high, (uint8_t)(value >> 8));
}

bool Lufia2DecompIsDirectPageOpcode(uint8_t opcode) {
    switch (opcode) {
    case 0xa5u: case 0x85u: case 0x64u:
    case 0xa6u: case 0xa4u: case 0x86u: case 0x84u:
    case 0xb5u: case 0x95u: case 0x74u: case 0xb4u: case 0x94u: case 0xb6u: case 0x96u:
    case 0x04u: case 0x14u: case 0xc6u: case 0xd6u: case 0xe6u: case 0xf6u:
    case 0x06u: case 0x16u: case 0x26u: case 0x36u:
    case 0x46u: case 0x56u: case 0x66u: case 0x76u:
        return true;
    default:
        return false;
    }
}

uint8_t Lufia2DecompMemoryReadOperation(uint8_t opcode) {
    switch (opcode) {
    case 0xc4u: case 0xccu:
        return 0xc0u;
    case 0xe4u: case 0xecu:
        return 0xe0u;
    case 0x24u: case 0x34u: case 0x2cu: case 0x3cu:
        return 0x89u;
    default:
        break;
    }

    const uint8_t group = opcode & 0xe0u;
    if (group == 0x80u || group == 0xa0u)
        return 0u;
    switch (opcode & 0x1fu) {
    case 0x05u: case 0x0du: case 0x0fu: case 0x15u:
    case 0x19u: case 0x1du: case 0x1fu:
        return group | 0x09u;
    default:
        return 0u;
    }
}

bool Lufia2DecompIsWramByte(uint32_t address) {
    const unsigned bank = address >> 16;
    return bank == 0x7eu || bank == 0x7fu ||
        ((bank & 0x7fu) < 0x40u && (address & 0xffffu) < 0x2000u);
}

uint32_t Lufia2DecompMemoryOperandAddress(const Interp816 *registers,
    unsigned operand, bool direct_page, bool long_address, unsigned index) {
    if (direct_page)
        return (uint16_t)(registers->dp + operand + index);
    const uint32_t base = long_address ? operand : ((uint32_t)registers->db << 16) | operand;
    return (base + index) & 0xffffffu;
}

void Lufia2DecompModifyWram(Interp816 *registers, uint8_t opcode,
    uint32_t low, uint32_t high, bool wide) {
    uint16_t value = Lufia2DecompReadData(registers, low, high, wide);
    const bool bit_mask = (opcode & 7u) == 4u;
    const uint16_t width_mask = wide ? 0xffffu : 0xffu;
    const uint16_t sign = wide ? 0x8000u : 0x80u;
    const bool rotate_right = (opcode & 0xe0u) == 0x60u;
    const bool low_bit = (value & 1u) != 0u;
    if (bit_mask) {
        registers->z = (value & registers->a) == 0u;
        value = opcode & 0x10u ? value & ~registers->a : value | registers->a;
    } else if (opcode < 0x40u) {
        const bool incoming = (opcode & 0x20u) != 0u && registers->c;
        registers->c = (value & sign) != 0u;
        value = (uint16_t)((value << 1) | incoming);
    } else if (opcode < 0x80u) {
        value = (value >> 1) | (rotate_right && registers->c ? sign : 0u);
        if (!rotate_right)
            registers->c = low_bit;
    } else {
        value = (uint16_t)(value + (opcode & 0x20u ? 1 : -1));
    }
    value &= width_mask;
    if (!wide) {
        registers->write(registers->mem, low, (uint8_t)value);
    } else if (!registers->write_word || !registers->write_word(registers->mem, low, high, value, true)) {
        registers->write(registers->mem, high, (uint8_t)(value >> 8));
        registers->write(registers->mem, low, (uint8_t)value);
    }
    if (!bit_mask) {
        registers->n = (value & sign) != 0u;
        registers->z = value == 0u;
        if (rotate_right)
            registers->c = low_bit;
    }
}

bool Lufia2DecompIsRamBlockMove(uint32_t pc) {
    return pc == 0x83057du || pc == 0x86057du;
}

LUFIA2_ROM_NOINLINE int Lufia2DecompRunBlockMove(Interp816 *registers, uint32_t pc, uint8_t opcode) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || \
    (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    return 0;
#endif
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 3u, &offset);
    const uint8_t *operands;
    if (cart) {
        operands = cart->rom + offset + 1u;
    } else {
        const CpuState *cpu = registers->mem;
        if (!Lufia2DecompIsRamBlockMove(pc) || opcode != 0x54u ||
            registers->k != (pc >> 16) || registers->pc != (uint16_t)pc ||
            registers->e || registers->waiting || registers->stopped ||
            registers->nmiWanted || registers->irqWanted ||
            !cpu || !cpu->ram || cpu->ram[(uint16_t)pc] != opcode ||
            !g_snes || !g_snes->cart)
            return 0;
        cart = g_snes->cart;
        if (cart->type != CART_LOROM || cart->superfx || cart->cx4 ||
            cart->dsp1 || cart->sdd1 || cart->sa1)
            return 0;
        operands = cpu->ram + (uint16_t)pc + 1u;
    }
    const uint32_t destination = ((uint32_t)operands[0] << 16) | registers->y;
    const uint32_t source = ((uint32_t)operands[1] << 16) | registers->x;
    if (!Lufia2DecompIsWramByte(destination) ||
        (!Lufia2DecompIsWramByte(source) && !Lufia2DecompIsLoRomDataByte(cart, source)))
        return 0;

    const uint32_t program_bank = pc & 0xff0000u;
    registers->cyclesUsed = 0u;
    (void)registers->read(registers->mem, program_bank | registers->pc++);
    g_interp816_cur_pc = pc;
    registers->cyclesUsed = 7u;
    const uint8_t destination_bank = registers->read(registers->mem, program_bank | registers->pc++);
    const uint8_t source_bank = registers->read(registers->mem, program_bank | registers->pc++);
    registers->db = destination_bank;
    const uint8_t value = registers->read(registers->mem, ((uint32_t)source_bank << 16) | registers->x);
    registers->write(registers->mem, ((uint32_t)destination_bank << 16) | registers->y, value);
    --registers->a;
    const int step = opcode == 0x54u ? 1 : -1;
    const unsigned mask = registers->xf ? 0xffu : 0xffffu;
    registers->x = (unsigned)(registers->x + step) & mask;
    registers->y = (unsigned)(registers->y + step) & mask;
    if (registers->a != 0xffffu)
        registers->pc = (uint16_t)pc;
    return registers->cyclesUsed;
}


bool Lufia2DecompRunTransferOrFlags(Interp816 *registers, uint8_t opcode) {
    uint8_t destination;
    uint16_t value;
    bool byte;
    switch (opcode) {
    case 0x18u: case 0x38u:
        registers->c = opcode == 0x38u;
        return true;
    case 0x58u: case 0x78u:
        registers->i = opcode == 0x78u;
        return true;
    case 0xb8u:
        registers->v = false;
        return true;
    case 0xd8u: case 0xf8u:
        registers->d = opcode == 0xf8u;
        return true;
    case 0xeau:
        return true;
    case 0xebu:
        Lufia2SpanExchangeAccumulatorBytes(registers);
        return true;
    case 0x1bu: case 0x9au:
        registers->sp = opcode == 0x1bu ? registers->a : registers->x;
        return true;
    case 0x5bu:
        registers->dp = registers->a;
        registers->n = (registers->dp & 0x8000u) != 0u;
        registers->z = registers->dp == 0u;
        return true;
    case 0x3bu: case 0x7bu:
        destination = 0xa9u;
        value = opcode == 0x3bu ? registers->sp : registers->dp;
        byte = false;
        break;
    case 0xbau:
        destination = 0xa2u;
        value = registers->sp;
        byte = registers->xf;
        break;
    case 0x8au: case 0x98u:
        destination = 0xa9u;
        value = opcode == 0x8au ? registers->x : registers->y;
        byte = registers->mf;
        break;
    case 0xaau: case 0xa8u:
        destination = opcode == 0xaau ? 0xa2u : 0xa0u;
        value = registers->a;
        byte = registers->xf;
        break;
    case 0x9bu: case 0xbbu:
        destination = opcode == 0xbbu ? 0xa2u : 0xa0u;
        value = opcode == 0xbbu ? registers->y : registers->x;
        byte = registers->xf;
        break;
    default:
        return false;
    }
    Lufia2DecompApplyOperand(registers, destination, byte ? (uint8_t)value : value, byte);
    return true;
}

static bool Lufia2DecompCanReadControlPointer(const Cart *cart, uint32_t address) {
    return Lufia2DecompIsWramByte(address) ||
        Lufia2DecompIsLoRomDataByte(cart, address | 0x800000u);
}

LUFIA2_ROM_NOINLINE int Lufia2DecompRunIndirectControlOpcode(Interp816 *registers, uint32_t pc, uint8_t opcode) {
    const bool far = opcode == 0xdcu;
    const bool call = opcode == 0xfcu;
    const bool indexed = opcode == 0x7cu || call;
    const uint32_t program_bank = pc & 0xff0000u;
    const uint32_t pointer_bank = indexed ? program_bank : 0u;
    const unsigned index = indexed ? registers->x : 0u;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 3u, &offset);
    if (!cart || (call && (registers->sp < 0x1f02u || registers->sp > 0x1fffu)))
        return 0;

    const unsigned expected_operand = cart->rom[offset + 1u] | ((unsigned)cart->rom[offset + 2u] << 8);
    const unsigned expected_pointer = expected_operand + index;
    for (unsigned byte = 0u; byte < (far ? 3u : 2u); ++byte)
        if (!Lufia2DecompCanReadControlPointer(cart, pointer_bank | (uint16_t)(expected_pointer + byte)))
            return 0;

    registers->cyclesUsed = 0u;
    (void)registers->read(registers->mem, program_bank | registers->pc++);
    g_interp816_cur_pc = pc;
    registers->cyclesUsed = call ? 8u : opcode == 0x6cu ? 5u : 6u;
    unsigned pointer = registers->read(registers->mem, program_bank | registers->pc++);
    pointer |= (unsigned)registers->read(registers->mem, program_bank | registers->pc++) << 8;
    pointer += index;
    const uint16_t destination = Lufia2DecompReadData(registers, pointer_bank | (uint16_t)pointer,
        pointer_bank | (uint16_t)(pointer + 1u), true);
    if (call) {
        const uint16_t return_address = (uint16_t)(registers->pc - 1u);
        registers->write(registers->mem, registers->sp, (uint8_t)(return_address >> 8));
        --registers->sp;
        registers->write(registers->mem, registers->sp, (uint8_t)return_address);
        --registers->sp;
    }
    registers->pc = destination;
    if (far)
        registers->k = registers->read(registers->mem, (uint16_t)(pointer + 2u));
    return registers->cyclesUsed;
}

int Lufia2DecompRunNativeRomControl(Interp816 *registers, uint32_t pc, uint8_t opcode) {
    (void)opcode;
    return Lufia2RunRecompiledStep(registers, pc);
}

int Lufia2DecompRunRomCall(Interp816 *registers, uint32_t pc, uint8_t opcode) {
    (void)opcode;
    return Lufia2RunRecompiledStep(registers, pc);
}

#undef LUFIA2_ROM_NOINLINE

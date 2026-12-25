#include "rom_code_guard.h"
#include "sprite_piece_spans.h"

#include "native_span_support.h"

int Lufia2DecompRunSpritePieceOffsets(Interp816 *registers, CpuState *cpu,
                                           uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch) {
    if (pc != 0x868c3bu || opcode != 0xc2u || registers->e || !registers->mf ||
        registers->xf || registers->dp || registers->waiting || registers->stopped ||
        registers->irqWanted || registers->nmiWanted || !cpu->ram ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 21u)
        return 0;

    unsigned rom_offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 10u, &rom_offset);
    if (!cart || Lufia2CodeDiffers(cart, rom_offset + 1u, "\x20\xb7\x5d\x85\x58\xc8\xc8\xe2\x20", 9u))
        return 0;

    const uint32_t pointer = cpu->ram[0x5du] |
        ((uint32_t)cpu->ram[0x5eu] << 8) | ((uint32_t)cpu->ram[0x5fu] << 16);
    const uint32_t expected_low = (pointer + registers->y) & 0xffffffu;
    const uint32_t expected_high = (expected_low + 1u) & 0xffffffu;
    if ((!Lufia2DecompIsWramByte(expected_low) && !Lufia2DecompIsLoRomDataByte(cart, expected_low)) ||
        (!Lufia2DecompIsWramByte(expected_high) && !Lufia2DecompIsLoRomDataByte(cart, expected_high)))
        return 0;

    Lufia2SpanFetch(registers, pc, 2u, false);
    registers->mf = false;
    Lufia2SpanAccountInstruction(cpu, 3u);

    Lufia2SpanFetch(registers, pc + 2u, 2u, true);
    uint32_t source = Lufia2DecompReadData(registers, 0x5du, 0x5eu, true);
    source |= (uint32_t)registers->read(registers->mem, 0x5fu) << 16;
    const uint32_t low = (source + registers->y) & 0xffffffu;
    const uint16_t offsets = Lufia2DecompReadData(registers, low, (low + 1u) & 0xffffffu, true);
    Lufia2DecompApplyOperand(registers, 0xa9u, offsets, false);
    Lufia2SpanAccountInstruction(cpu, 7u);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        Lufia2SpanFlushApu(cpu);

    Lufia2SpanFetch(registers, pc + 4u, 2u, true);
    Lufia2DecompWriteData(registers, 0x58u, 0x59u, offsets, true);
    Lufia2SpanAccountInstruction(cpu, 4u);
    Lufia2SpanFlushApu(cpu);

    for (unsigned offset = 6u; offset < 8u; ++offset) {
        Lufia2SpanFetch(registers, pc + offset, 1u, true);
        ++registers->y;
        registers->z = registers->y == 0;
        registers->n = (registers->y & 0x8000u) != 0;
        Lufia2SpanAccountInstruction(cpu, 2u);
    }

    Lufia2SpanFetch(registers, pc + 8u, 2u, true);
    registers->mf = true;
    registers->cyclesUsed = 3u;
    registers->pc = (uint16_t)(pc + 10u);
    Lufia2SpanAccountInstruction(cpu, 3u);
    return 21;
}

int Lufia2DecompRunSpritePiecePosition(Interp816 *registers, CpuState *cpu,
                                            uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch,
                                            uint64_t write_epoch, long *tail_steps) {
    if (pc != 0x868c45u || opcode != 0x5au || registers->e || !registers->mf ||
        registers->xf || registers->dp || registers->waiting || registers->stopped ||
        registers->irqWanted || registers->nmiWanted || !cpu->ram ||
        registers->sp < 0x1f02u || registers->sp > 0x1fffu || registers->x >= 48u ||
        !Lufia2DecompIsWramByte(((uint32_t)registers->db << 16) | 0x1417u) ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 54u)
        return 0;

    const unsigned oam_index = cpu->ram[0x5au] | ((unsigned)cpu->ram[0x5bu] << 8);
    if (oam_index > 0x1feu)
        return 0;

    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 27u, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u,
        "\xa4\x5a\xbd\x88\x13\x38\xe5\x59\x99\x00\x01\xc8\xea"
        "\xbd\xe8\x13\x38\xe5\x58\x99\x00\x01\xc8\x84\x5a\x7a", 26u))
        return 0;

    Lufia2SpanFetch(registers, pc, 1u, false);
    registers->write(registers->mem, registers->sp--, (uint8_t)(registers->y >> 8));
    registers->write(registers->mem, registers->sp--, (uint8_t)registers->y);
    Lufia2SpanAccountInstruction(cpu, 4u);
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 1u, 2u, true);
    const uint16_t destination = Lufia2DecompReadData(registers, 0x5au, 0x5bu, true);
    Lufia2DecompApplyOperand(registers, 0xa0u, destination, false);
    Lufia2SpanAccountInstruction(cpu, 4u);
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    unsigned cycles = 8u;
    const uint32_t bank = (uint32_t)registers->db << 16;
    uint32_t instruction = pc + 3u;
    for (unsigned axis = 0; axis < 2u; ++axis) {
        const unsigned actor_base = axis ? 0x13e8u : 0x1388u;
        const unsigned coordinate = actor_base + registers->x;
        const unsigned load_cycles = 4u + ((coordinate >> 8) != (actor_base >> 8));
        Lufia2SpanFetch(registers, instruction, 3u, true);
        const uint8_t actor_position = registers->read(registers->mem, bank | coordinate);
        Lufia2DecompApplyOperand(registers, 0xa9u, actor_position, true);
        Lufia2SpanAccountInstruction(cpu, load_cycles);
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

        Lufia2SpanFetch(registers, instruction + 3u, 1u, true);
        registers->c = true;
        Lufia2SpanAccountInstruction(cpu, 2u);

        Lufia2SpanFetch(registers, instruction + 4u, 2u, true);
        const uint8_t piece_offset = registers->read(registers->mem, 0x59u - axis);
        Lufia2DecompApplyOperand(registers, 0xe9u, piece_offset, true);
        Lufia2SpanAccountInstruction(cpu, 3u);
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

        const unsigned store_cycles = 6u;
        Lufia2SpanFetch(registers, instruction + 6u, 3u, true);
        registers->write(registers->mem, bank | (0x100u + registers->y), (uint8_t)registers->a);
        Lufia2SpanAccountInstruction(cpu, store_cycles);
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

        Lufia2SpanFetch(registers, instruction + 9u, 1u, true);
        Lufia2DecompApplyOperand(registers, 0xa0u, (uint16_t)(registers->y + 1u), false);
        Lufia2SpanAccountInstruction(cpu, 2u);
        cycles += load_cycles + store_cycles + 7u;
        if (!axis) {
            Lufia2SpanFetch(registers, instruction + 10u, 1u, true);
            Lufia2SpanAccountInstruction(cpu, 2u);
            cycles += 2u;
            instruction += 11u;
        }
    }

    Lufia2SpanFetch(registers, pc + 24u, 2u, true);
    Lufia2DecompWriteData(registers, 0x5au, 0x5bu, registers->y, true);
    Lufia2SpanAccountInstruction(cpu, 4u);
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 26u, 1u, true);
    uint16_t source_index = registers->read(registers->mem, ++registers->sp);
    source_index |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
    Lufia2DecompApplyOperand(registers, 0xa0u, source_index, false);
    registers->pc = (uint16_t)(pc + 27u);
    registers->cyclesUsed = 5u;
    Lufia2SpanAccountInstruction(cpu, 5u);
    *tail_steps = Lufia2SpanReadProgressChanged(dynamic_epoch) ? 0 : 1;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    return cycles + 9u;
}

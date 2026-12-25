#include "render_timing_spans.h"

#include "native_span_support.h"
#include "rom_code_guard.h"

int Lufia2DecompRunSceneGlyphEntry(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    const uint32_t bank = (uint32_t)registers->db << 16;
    if (pc != 0x80c7c2u || opcode != 0x08u || registers->e || !registers->mf || registers->xf ||
        registers->dp || registers->sp < 0x1f02u || registers->sp > 0x1fffu ||
        !Lufia2DecompIsWramByte(bank | 0x09adu) ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 25u)
        return 0;

    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 15u, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, "\x8b\x7b\xad\xad\x09\xaa\xbf\x15\xc8\x80\x85\x57\xc2\x30", 14u) ||
        !Lufia2DecompIsLoRomDataByte(cart, 0x80c914u))
        return 0;

    Lufia2SpanFetch(registers, pc, 1u, false);
    registers->write(registers->mem, registers->sp--, interp816_getFlags(registers));
    Lufia2SpanAccountInstruction(cpu, 3u);
    long progress = Lufia2SpanProgressChanged(dynamic_epoch, write_epoch) ? 1 : 0;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 1u, 1u, true);
    registers->write(registers->mem, registers->sp--, registers->db);
    Lufia2SpanAccountInstruction(cpu, 3u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 2;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 2u, 1u, true);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0u, false);
    Lufia2SpanAccountInstruction(cpu, 2u);
    Lufia2SpanFetch(registers, pc + 3u, 3u, true);
    const uint8_t font_flags = registers->read(registers->mem, bank | 0x09adu);
    Lufia2DecompApplyOperand(registers, 0xa9u, font_flags, true);
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = 4;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 6u, 1u, true);
    Lufia2DecompApplyOperand(registers, 0xa2u, font_flags, false);
    Lufia2SpanAccountInstruction(cpu, 2u);
    Lufia2SpanFetch(registers, pc + 7u, 4u, true);
    const uint32_t attributes_address = 0x80c815u + registers->x;
    const uint8_t attributes = registers->read(registers->mem, attributes_address);
    Lufia2DecompApplyOperand(registers, 0xa9u, attributes, true);
    Lufia2SpanAccountInstruction(cpu, 5u);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = 6;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 11u, 2u, true);
    registers->write(registers->mem, 0x57u, attributes);
    Lufia2SpanAccountInstruction(cpu, 3u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 7;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 13u, 2u, true);
    registers->mf = false;
    registers->pc = 0xc7d1u;
    registers->cyclesUsed = 3u;
    Lufia2SpanAccountInstruction(cpu, 3u);
    *tail_steps = progress ? 8 - progress : -7;
    return 25;
}

int Lufia2DecompRunSceneGlyphSelect(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                 uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    const uint32_t address = ((uint32_t)registers->db << 16) | 0x09afu;
    if (pc != 0x80c7d1u || opcode != 0xadu || registers->e || registers->mf || registers->xf ||
        !Lufia2DecompIsWramByte(address + 1u) || registers->waiting || registers->stopped ||
        registers->irqWanted || registers->nmiWanted || BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 21u)
        return 0;

    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 17u, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, "\xaf\x09\xc9\x10\x00\xd0\x03\xa9\x20\x00\x38\xe9\x20\x00\x90\x30", 16u))
        return 0;

    Lufia2SpanFetch(registers, pc, 3u, false);
    const uint16_t glyph = Lufia2DecompReadData(registers, address, address + 1u, true);
    Lufia2DecompApplyOperand(registers, 0xa9u, glyph, false);
    Lufia2SpanAccountInstruction(cpu, 5u);
    const bool read_progress = Lufia2SpanReadProgressChanged(dynamic_epoch);
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 3u, 3u, true);
    Lufia2DecompApplyOperand(registers, 0xc9u, 0x10u, false);
    Lufia2SpanAccountInstruction(cpu, 3u);
    const bool map_space = registers->z;
    Lufia2SpanFetch(registers, pc + 6u, 2u, true);
    Lufia2SpanAccountInstruction(cpu, map_space ? 2u : 3u);

    if (map_space) {
        Lufia2SpanFetch(registers, pc + 8u, 3u, true);
        Lufia2DecompApplyOperand(registers, 0xa9u, 0x20u, false);
        Lufia2SpanAccountInstruction(cpu, 3u);
    }
    Lufia2SpanFetch(registers, pc + 11u, 1u, true);
    registers->c = true;
    Lufia2SpanAccountInstruction(cpu, 2u);
    Lufia2SpanFetch(registers, pc + 12u, 3u, true);
    Lufia2DecompApplyOperand(registers, 0xe9u, 0x20u, false);
    Lufia2SpanAccountInstruction(cpu, 3u);

    Lufia2SpanFetch(registers, pc + 15u, 2u, true);
    registers->pc = registers->c ? 0xc7e2u : 0xc812u;
    registers->cyclesUsed = registers->c ? 2u : 3u;
    Lufia2SpanAccountInstruction(cpu, registers->cyclesUsed);
    const long steps = map_space ? 7 : 6;
    *tail_steps = read_progress ? steps - 1 : 1 - steps;
    return (map_space ? 18u : 16u) + registers->cyclesUsed;
}

int Lufia2DecompRunSceneGlyphSetup(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    const uint32_t bank = (uint32_t)registers->db << 16;
    if (pc != 0x80c7e2u || opcode != 0x0au || registers->e || registers->mf || registers->xf ||
        registers->dp || registers->sp < 0x1f01u || registers->sp > 0x1fffu ||
        !Lufia2DecompIsWramByte(bank | 0x09b2u) || !Lufia2DecompIsWramByte(bank | 0x09b6u) ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 39u)
        return 0;

    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 22u, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, "\x0a\x0a\x0a\x18\xaa\xac\xb1\x09\x8c\xb5\x09"
        "\xe2\x20\xa9\x7e\x48\xab\xa9\x10\x85\x58", 21u))
        return 0;

    for (unsigned shift = 0; shift < 4u; ++shift) {
        Lufia2SpanFetch(registers, pc + shift, 1u, shift != 0u);
        registers->c = (registers->a & 0x8000u) != 0u;
        Lufia2DecompApplyOperand(registers, 0xa9u, (uint16_t)(registers->a << 1), false);
        Lufia2SpanAccountInstruction(cpu, 2u);
    }
    Lufia2SpanFetch(registers, pc + 4u, 1u, true);
    registers->c = false;
    Lufia2SpanAccountInstruction(cpu, 2u);
    Lufia2SpanFetch(registers, pc + 5u, 1u, true);
    Lufia2DecompApplyOperand(registers, 0xa2u, registers->a, false);
    Lufia2SpanAccountInstruction(cpu, 2u);

    Lufia2SpanFetch(registers, pc + 6u, 3u, true);
    const uint16_t position = Lufia2DecompReadData(registers, bank | 0x09b1u, bank | 0x09b2u, true);
    Lufia2DecompApplyOperand(registers, 0xa0u, position, false);
    Lufia2SpanAccountInstruction(cpu, 5u);
    long progress = Lufia2SpanReadProgressChanged(dynamic_epoch) ? 7 : 0;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 9u, 3u, true);
    Lufia2DecompWriteData(registers, bank | 0x09b5u, bank | 0x09b6u, position, true);
    Lufia2SpanAccountInstruction(cpu, 5u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 8;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 12u, 2u, true);
    registers->mf = true;
    Lufia2SpanAccountInstruction(cpu, 3u);
    Lufia2SpanFetch(registers, pc + 14u, 2u, true);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x7eu, true);
    Lufia2SpanAccountInstruction(cpu, 2u);

    Lufia2SpanFetch(registers, pc + 16u, 1u, true);
    registers->write(registers->mem, registers->sp--, (uint8_t)registers->a);
    Lufia2SpanAccountInstruction(cpu, 3u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 11;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 17u, 1u, true);
    registers->db = registers->read(registers->mem, ++registers->sp);
    registers->z = registers->db == 0u;
    registers->n = (registers->db & 0x80u) != 0u;
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = 12;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 18u, 2u, true);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x10u, true);
    Lufia2SpanAccountInstruction(cpu, 2u);
    Lufia2SpanFetch(registers, pc + 20u, 2u, true);
    registers->write(registers->mem, 0x58u, 0x10u);
    registers->pc = 0xc7f8u;
    registers->cyclesUsed = 3u;
    Lufia2SpanAccountInstruction(cpu, 3u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 14;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    *tail_steps = progress ? 14 - progress : -13;
    return 39;
}

int Lufia2DecompRunSceneGlyphRow(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                              uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    if (pc != 0x80c7f8u || opcode != 0xbfu || registers->e || !registers->mf || registers->xf ||
        registers->db != 0x7eu || registers->dp || registers->y == 0xffffu ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 34u)
        return 0;

    unsigned offset;
    const uint32_t source = 0x9af970u + registers->x;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 19u, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, "\x70\xf9\x9a\x99\x00\x00\xa5\x57"
        "\x99\x01\x00\xe8\xc8\xc8\xc6\x58\xd0\xed", 18u) ||
        !Lufia2DecompIsLoRomDataByte(cart, source))
        return 0;

    const uint32_t destination = 0x7e0000u | registers->y;
    Lufia2SpanFetch(registers, pc, 4u, false);
    const uint8_t pixels = registers->read(registers->mem, source);
    Lufia2DecompApplyOperand(registers, 0xa9u, pixels, true);
    Lufia2SpanAccountInstruction(cpu, 5u);
    long progress = Lufia2SpanReadProgressChanged(dynamic_epoch) ? 1 : 0;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 4u, 3u, true);
    registers->write(registers->mem, destination, pixels);
    Lufia2SpanAccountInstruction(cpu, 6u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 2;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 7u, 2u, true);
    const uint8_t attributes = registers->read(registers->mem, 0x57u);
    Lufia2DecompApplyOperand(registers, 0xa9u, attributes, true);
    Lufia2SpanAccountInstruction(cpu, 3u);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = 3;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 9u, 3u, true);
    registers->write(registers->mem, destination + 1u, attributes);
    Lufia2SpanAccountInstruction(cpu, 6u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 4;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 12u, 1u, true);
    Lufia2DecompApplyOperand(registers, 0xa2u, (uint16_t)(registers->x + 1u), false);
    Lufia2SpanAccountInstruction(cpu, 2u);
    for (unsigned byte = 0; byte < 2u; ++byte) {
        Lufia2SpanFetch(registers, pc + 13u + byte, 1u, true);
        Lufia2DecompApplyOperand(registers, 0xa0u, (uint16_t)(registers->y + 1u), false);
        Lufia2SpanAccountInstruction(cpu, 2u);
    }

    Lufia2SpanFetch(registers, pc + 15u, 2u, true);
    Lufia2DecompModifyWram(registers, 0xc6u, 0x58u, 0x59u, false);
    Lufia2SpanAccountInstruction(cpu, 5u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 8;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 17u, 2u, true);
    registers->pc = registers->z ? 0xc80bu : 0xc7f8u;
    registers->cyclesUsed = registers->z ? 2u : 3u;
    Lufia2SpanAccountInstruction(cpu, registers->cyclesUsed);
    *tail_steps = progress ? 9 - progress : -8;
    return 31u + registers->cyclesUsed;
}

int Lufia2DecompRunSceneGlyphReturn(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                 uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    const bool write_cursor = pc == 0x80c80bu;
    const bool restore = write_cursor || pc == 0x80c812u;
    const unsigned cycles = write_cursor ? 19u : restore ? 8u : 6u;
    if ((!restore && pc != 0x80c814u) || opcode != (write_cursor ? 0xc2u : restore ? 0xabu : 0x6bu) ||
        registers->e || (write_cursor && registers->xf) ||
        registers->sp < 0x1f00u || registers->sp > (restore ? 0x1ffdu : 0x1ffcu) ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < cycles)
        return 0;

    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, write_cursor ? 9u : restore ? 2u : 1u, &offset);
    if (!cart || (write_cursor && Lufia2CodeDiffers(cart, offset + 1u, "\x20\x98\x8f\xb1\x09\x00\xab\x28", 8u)) ||
        (!write_cursor && restore && Lufia2CodeByteDiffers(cart, offset + 1u, 0x28u)))
        return 0;

    if (!restore) {
        Lufia2SpanFetch(registers, pc, 1u, false);
        uint16_t target = registers->read(registers->mem, ++registers->sp);
        target |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
        registers->k = registers->read(registers->mem, ++registers->sp);
        registers->pc = (uint16_t)(target + 1u);
        registers->cyclesUsed = 6u;
        Lufia2SpanAccountInstruction(cpu, 6u);
        *tail_steps = Lufia2SpanReadProgressChanged(dynamic_epoch) ? 0 : -1;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
        return 6;
    }

    long progress = 0;
    if (write_cursor) {
        Lufia2SpanFetch(registers, pc, 2u, false);
        registers->mf = false;
        Lufia2SpanAccountInstruction(cpu, 3u);
        Lufia2SpanFetch(registers, pc + 2u, 1u, true);
        Lufia2DecompApplyOperand(registers, 0xa9u, registers->y, false);
        Lufia2SpanAccountInstruction(cpu, 2u);

        Lufia2SpanFetch(registers, pc + 3u, 4u, true);
        Lufia2DecompWriteData(registers, 0x09b1u, 0x09b2u, registers->a, true);
        Lufia2SpanAccountInstruction(cpu, 6u);
        progress = Lufia2SpanProgressChanged(dynamic_epoch, write_epoch) ? 3 : 0;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    }

    const uint32_t restore_pc = write_cursor ? pc + 7u : pc;
    Lufia2SpanFetch(registers, restore_pc, 1u, write_cursor);
    registers->db = registers->read(registers->mem, ++registers->sp);
    registers->z = registers->db == 0u;
    registers->n = (registers->db & 0x80u) != 0u;
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = write_cursor ? 4 : 1;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, restore_pc + 1u, 1u, true);
    interp816_setFlags(registers, registers->read(registers->mem, ++registers->sp));
    registers->pc = 0xc814u;
    registers->cyclesUsed = 4u;
    Lufia2SpanAccountInstruction(cpu, 4u);
    const long steps = write_cursor ? 5 : 2;
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = steps;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    *tail_steps = progress ? steps - progress : 1 - steps;
    return cycles;
}

int Lufia2DecompRunBattleGaugeFill(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                        uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    if (pc != 0x81e5e7u || opcode != 0x9du || registers->e || registers->mf || registers->xf ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        !Lufia2DecompFrameRangeQuiet(pc, pc + 8u))
        return 0;
    unsigned count = registers->y ? registers->y : 0x10000u;
    if (count > 8u)
        count = 8u;
    const uint64_t room = BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) / 16u;
    if (room < count)
        count = (unsigned)room;
    if (!count)
        return 0;

    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 8u, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, "\x00\x00\xe8\xe8\x88\xd0\xf8", 7u))
        return 0;
    const uint32_t bank = (uint32_t)registers->db << 16;
    for (unsigned word = 0; word < count; ++word) {
        const uint32_t address = bank + (uint16_t)(registers->x + word * 2u);
        if (!Lufia2DecompIsWramByte(address) || !Lufia2DecompIsWramByte((address + 1u) & 0xffffffu))
            return 0;
    }

    unsigned cycles = 0;
    long progress = 0;
    for (unsigned word = 0; word < count; ++word) {
        Lufia2SpanFetch(registers, pc, 3u, word != 0u);
        const uint32_t address = bank + registers->x;
        Lufia2DecompWriteData(registers, address, (address + 1u) & 0xffffffu, registers->a, true);
        Lufia2SpanAccountInstruction(cpu, 7u);
        if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
            progress = word * 5u + 1u;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
        for (unsigned increment = 0; increment < 2u; ++increment) {
            Lufia2SpanFetch(registers, pc + 3u + increment, 1u, true);
            Lufia2DecompApplyOperand(registers, 0xa2u, (uint16_t)(registers->x + 1u), false);
            Lufia2SpanAccountInstruction(cpu, 2u);
        }
        Lufia2SpanFetch(registers, pc + 5u, 1u, true);
        Lufia2DecompApplyOperand(registers, 0xa0u, (uint16_t)(registers->y - 1u), false);
        Lufia2SpanAccountInstruction(cpu, 2u);
        Lufia2SpanFetch(registers, pc + 6u, 2u, true);
        registers->pc = registers->z ? (uint16_t)(pc + 8u) : (uint16_t)pc;
        registers->cyclesUsed = registers->z ? 2u : 3u;
        Lufia2SpanAccountInstruction(cpu, registers->cyclesUsed);
        cycles += 13u + registers->cyclesUsed;
    }
    const long instructions = count * 5u;
    *tail_steps = progress ? instructions - progress : 1 - instructions;
    return (int)cycles;
}

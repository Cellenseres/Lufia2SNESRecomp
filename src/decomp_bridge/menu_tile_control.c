#include "menu_control_spans.h"

#include "native_span_support.h"
#include "rom_code_guard.h"

int Lufia2DecompRunMenuPaletteApply(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                               uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    const uint32_t palette_flags = ((uint32_t)registers->db << 16) | 0x0564u;
    if (pc != 0x808d5du || opcode != 0x0au || registers->e || !registers->mf ||
        registers->sp < 0x1f01u || registers->sp > 0x1ffdu || !Lufia2DecompIsWramByte(palette_flags) ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 31u)
        return 0;

    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 15u, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, "\x0a\x48\xad\x64\x05\x29\xe3\x03\x01\x8d\x64\x05\x68\x60", 14u))
        return 0;

    for (unsigned shift = 0; shift < 2u; ++shift) {
        Lufia2SpanFetch(registers, pc + shift, 1u, shift != 0u);
        const uint8_t palette = (uint8_t)registers->a;
        registers->c = (palette & 0x80u) != 0u;
        Lufia2DecompApplyOperand(registers, 0xa9u, (uint8_t)(palette << 1), true);
        Lufia2SpanAccountInstruction(cpu, 2u);
    }
    Lufia2SpanFetch(registers, pc + 2u, 1u, true);
    registers->write(registers->mem, registers->sp--, (uint8_t)registers->a);
    Lufia2SpanAccountInstruction(cpu, 3u);
    long progress = (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch)) ? 3 : 0;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 3u, 3u, true);
    Lufia2DecompApplyOperand(registers, 0xa9u, registers->read(registers->mem, palette_flags), true);
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = 4;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 6u, 2u, true);
    Lufia2DecompApplyOperand(registers, 0x29u, 0xe3u, true);
    Lufia2SpanAccountInstruction(cpu, 2u);
    Lufia2SpanFetch(registers, pc + 8u, 2u, true);
    const uint8_t palette = registers->read(registers->mem, registers->sp + 1u);
    Lufia2DecompApplyOperand(registers, 0x09u, palette, true);
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = 6;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 10u, 3u, true);
    registers->write(registers->mem, palette_flags, (uint8_t)registers->a);
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 7;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 13u, 1u, true);
    Lufia2DecompApplyOperand(registers, 0xa9u, registers->read(registers->mem, ++registers->sp), true);
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = 8;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanNearReturn(registers, cpu, pc + 14u);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = 9;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    *tail_steps = progress ? 9 - progress : -8;
    return 31;
}

int Lufia2DecompRunMenuPaletteDispatch(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                  uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    const bool call = pc == 0x808d22u;
    if ((!call && pc != 0x808d28u) || opcode != (call ? 0xb7u : 0x82u) || registers->e ||
        (call && (!registers->mf || registers->xf || registers->dp || !cpu->ram ||
        cpu->ram != g_snes->ram || registers->sp < 0x1f02u || registers->sp > 0x1fffu)) ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < (call ? 14u : 4u))
        return 0;

    unsigned offset;
    const unsigned length = call ? 6u : 3u;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, length, &offset);
    const char *signature = call ? "\x5d\xc8\x20\x5d\x8d" : "\x7f\xfb";
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, signature, length - 1u))
        return 0;

    if (!call) {
        Lufia2SpanFetch(registers, pc, 3u, false);
        registers->pc = 0x88aau;
        registers->cyclesUsed = 4u;
        Lufia2SpanAccountInstruction(cpu, 4u);
        *tail_steps = -1;
        return 4;
    }

    const uint32_t pointer = cpu->ram[0x5du] | ((uint32_t)cpu->ram[0x5eu] << 8) |
        ((uint32_t)cpu->ram[0x5fu] << 16);
    const uint32_t source = (pointer + registers->y) & 0xffffffu;
    if (!Lufia2DecompIsLoRomDataByte(cart, source) && !Lufia2DecompIsWramByte(source))
        return 0;
    Lufia2SpanFetch(registers, pc, 2u, false);
    uint32_t address = Lufia2DecompReadData(registers, 0x5du, 0x5eu, true);
    address |= (uint32_t)registers->read(registers->mem, 0x5fu) << 16;
    const uint8_t palette = registers->read(registers->mem, (address + registers->y) & 0xffffffu);
    Lufia2DecompApplyOperand(registers, 0xa9u, palette, true);
    Lufia2SpanAccountInstruction(cpu, 6u);
    const bool read_progress = Lufia2SpanReadProgressChanged(dynamic_epoch);
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 2u, 1u, true);
    Lufia2DecompApplyOperand(registers, 0xa0u, registers->y + 1u, false);
    Lufia2SpanAccountInstruction(cpu, 2u);

    Lufia2SpanFetch(registers, pc + 3u, 3u, true);
    registers->write(registers->mem, registers->sp--, 0x8du);
    registers->write(registers->mem, registers->sp--, 0x27u);
    registers->pc = 0x8d5du;
    registers->cyclesUsed = 6u;
    Lufia2SpanAccountInstruction(cpu, 6u);
    const bool call_progress = Lufia2SpanProgressChanged(dynamic_epoch, write_epoch);
    *tail_steps = call_progress ? 0 : read_progress ? 2 : -2;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    return 14;
}

#if defined(_MSC_VER)
__declspec(noinline)
#elif defined(__GNUC__)
__attribute__((noinline))
#endif
int Lufia2DecompRunMenuTileBlockStart(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                  uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    if (pc != 0x8280a5u || opcode != 0xa2u || registers->e || registers->mf || registers->xf ||
        registers->dp || registers->waiting || registers->stopped || registers->irqWanted ||
        registers->nmiWanted || BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 19u ||
        !Lufia2DecompFrameRangeQuiet(0x8280a5u, 0x8280b0u))
        return 0;

    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 11u, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, "\x04\x00\x86\x56\x86\x58\xa6\x54\xa5\x5a", 10u))
        return 0;

    Lufia2SpanFetch(registers, pc, 3u, false);
    Lufia2DecompApplyOperand(registers, 0xa2u, 4u, false);
    Lufia2SpanAccountInstruction(cpu, 3u);
    long progress = 0;
    for (unsigned field = 0; field < 2; ++field) {
        const uint32_t address = 0x56u + 2u * field;
        Lufia2SpanFetch(registers, pc + 3u + 2u * field, 2u, true);
        Lufia2DecompWriteData(registers, address, address + 1u, registers->x, true);
        Lufia2SpanAccountInstruction(cpu, 4u);
        if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
            progress = 2u + field;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    }

    Lufia2SpanFetch(registers, pc + 7u, 2u, true);
    const uint16_t position = Lufia2DecompReadData(registers, 0x54u, 0x55u, true);
    Lufia2DecompApplyOperand(registers, 0xa2u, position, false);
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = 4;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 9u, 2u, true);
    const uint16_t tile = Lufia2DecompReadData(registers, 0x5au, 0x5bu, true);
    Lufia2DecompApplyOperand(registers, 0xa9u, tile, false);
    registers->pc = 0x80b0u;
    registers->cyclesUsed = 4u;
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = 5;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    *tail_steps = progress ? 5 - progress : -4;
    return 19;
}

#if defined(_MSC_VER)
__declspec(noinline)
#elif defined(__GNUC__)
__attribute__((noinline))
#endif
int Lufia2DecompRunMenuTileBlockRow(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    const bool first = pc == 0x8280b0u;
    const bool finish = pc == 0x8280c9u;
    if ((!first && !finish && pc != 0x8280bdu) ||
        opcode != (first ? 0xa4u : finish ? 0x60u : 0xa8u) ||
        registers->e || registers->mf || registers->xf || registers->dp ||
        (!first && !finish && registers->d) ||
        registers->sp < (first ? 0x1f01u : 0x1f00u) || registers->sp > (first ? 0x1fffu : 0x1ffdu) ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < (first ? 8u : finish ? 6u : 26u) ||
        !Lufia2DecompFrameRangeQuiet(pc, pc + (first ? 3u : finish ? 1u : 12u)))
        return 0;

    unsigned offset;
    const unsigned length = first ? 3u : finish ? 1u : 12u;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, length, &offset);
    const char *signature = first ? "\x56\xda" : "\x68\x18\x69\x40\x00\xaa\x98\xc6\x58\xd0\xe7";
    if (!cart || (!finish && Lufia2CodeDiffers(cart, offset + 1u, signature, length - 1u)))
        return 0;

    if (finish) {
        Lufia2SpanFetch(registers, pc, 1u, false);
        uint16_t address = registers->read(registers->mem, ++registers->sp);
        address |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
        registers->pc = (uint16_t)(address + 1u);
        registers->cyclesUsed = 6u;
        Lufia2SpanAccountInstruction(cpu, 6u);
        *tail_steps = Lufia2SpanReadProgressChanged(dynamic_epoch) ? 0 : -1;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
        return 6;
    }

    if (first) {
        Lufia2SpanFetch(registers, pc, 2u, false);
        const uint16_t columns = Lufia2DecompReadData(registers, 0x56u, 0x57u, true);
        Lufia2DecompApplyOperand(registers, 0xa0u, columns, false);
        Lufia2SpanAccountInstruction(cpu, 4u);
        const bool read_progress = Lufia2SpanReadProgressChanged(dynamic_epoch);
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

        Lufia2SpanFetch(registers, pc + 2u, 1u, true);
        registers->write(registers->mem, registers->sp--, (uint8_t)(registers->x >> 8));
        registers->write(registers->mem, registers->sp--, (uint8_t)registers->x);
        registers->pc = 0x80b3u;
        registers->cyclesUsed = 4u;
        Lufia2SpanAccountInstruction(cpu, 4u);
        const bool stack_progress = Lufia2SpanProgressChanged(dynamic_epoch, write_epoch);
        *tail_steps = stack_progress ? 0 : read_progress ? 1 : -1;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
        return 8;
    }

    Lufia2SpanFetch(registers, pc, 1u, false);
    Lufia2DecompApplyOperand(registers, 0xa0u, registers->a, false);
    Lufia2SpanAccountInstruction(cpu, 2u);
    Lufia2SpanFetch(registers, pc + 1u, 1u, true);
    uint16_t start = registers->read(registers->mem, ++registers->sp);
    start |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
    Lufia2DecompApplyOperand(registers, 0xa9u, start, false);
    Lufia2SpanAccountInstruction(cpu, 5u);
    long progress = Lufia2SpanReadProgressChanged(dynamic_epoch) ? 2 : 0;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 2u, 1u, true);
    registers->c = false;
    Lufia2SpanAccountInstruction(cpu, 2u);
    Lufia2SpanFetch(registers, pc + 3u, 3u, true);
    Lufia2DecompApplyOperand(registers, 0x69u, 64u, false);
    Lufia2SpanAccountInstruction(cpu, 3u);
    Lufia2SpanFetch(registers, pc + 6u, 1u, true);
    Lufia2DecompApplyOperand(registers, 0xa2u, registers->a, false);
    Lufia2SpanAccountInstruction(cpu, 2u);
    Lufia2SpanFetch(registers, pc + 7u, 1u, true);
    Lufia2DecompApplyOperand(registers, 0xa9u, registers->y, false);
    Lufia2SpanAccountInstruction(cpu, 2u);

    Lufia2SpanFetch(registers, pc + 8u, 2u, true);
    Lufia2DecompModifyWram(registers, 0xc6u, 0x58u, 0x59u, true);
    Lufia2SpanAccountInstruction(cpu, 7u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 7;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    Lufia2SpanFetch(registers, pc + 10u, 2u, true);
    registers->pc = registers->z ? 0x80c9u : 0x80b0u;
    registers->cyclesUsed = registers->z ? 2u : 3u;
    Lufia2SpanAccountInstruction(cpu, registers->cyclesUsed);
    *tail_steps = progress ? 8 - progress : -7;
    return 23u + registers->cyclesUsed;
}

int Lufia2DecompRunMenuSlotPaletteSetup(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                    uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    const bool change_width = pc == 0x86911fu;
    const bool initialize = change_width || pc == 0x869121u;
    const uint32_t bank = (uint32_t)registers->db << 16;
    if ((!initialize && pc != 0x869130u) || opcode != (change_width ? 0xc2u : initialize ? 0xa2u : 0xa6u) ||
        registers->e || (!change_width && registers->mf) || registers->xf || registers->dp ||
        !Lufia2DecompIsWramByte(bank | 0x0b7bu) ||
        (!initialize && (registers->d || registers->sp < 0x1f00u || registers->sp > 0x1fffu ||
        !cpu->ram || cpu->ram != g_snes->ram || cpu->ram[0x05u])) ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < (change_width ? 27u : initialize ? 24u : 51u))
        return 0;

    unsigned offset;
    const unsigned length = change_width ? 17u : initialize ? 15u : 32u;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, length, &offset);
    const char *signature = initialize ? "\xa0\x04\x86\x02\xad\x7a\x0a\x29\xff\x00\x85\x15\x64\x04" :
        "\x04\xbd\x7b\x0a\x29\xff\x00\xaa\x8b\xbf\x65\x91\x86\x29\xff\x00\x0a\x0a\x0a\x0a\x0a"
        "\x18\x69\xf8\xcc\xaa\xa4\x02\xa9\x1f\x00";
    const unsigned width_bytes = change_width ? 2u : 0u;
    if (!cart || (change_width && Lufia2CodeDiffers(cart, offset + 1u, "\x20\xa2", 2u)) ||
        Lufia2CodeDiffers(cart, offset + 1u + width_bytes, signature, length - 1u - width_bytes) ||
        (!initialize && !Lufia2DecompIsLoRomDataByte(cart, 0x869265u)))
        return 0;

    long progress = 0;
    if (initialize) {
        if (change_width) {
            Lufia2SpanFetch(registers, pc, 2u, false);
            registers->mf = false;
            Lufia2SpanAccountInstruction(cpu, 3u);
            pc += 2u;
        }
        Lufia2SpanFetch(registers, pc, 3u, change_width);
        Lufia2DecompApplyOperand(registers, 0xa2u, 0x04a0u, false);
        Lufia2SpanAccountInstruction(cpu, 3u);
        Lufia2SpanFetch(registers, pc + 3u, 2u, true);
        Lufia2DecompWriteData(registers, 0x02u, 0x03u, registers->x, true);
        Lufia2SpanAccountInstruction(cpu, 4u);
        if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
            progress = 2;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

        Lufia2SpanFetch(registers, pc + 5u, 3u, true);
        const uint16_t count = Lufia2DecompReadData(registers, bank | 0x0a7au, bank | 0x0a7bu, true);
        Lufia2DecompApplyOperand(registers, 0xa9u, count, false);
        Lufia2SpanAccountInstruction(cpu, 5u);
        if (Lufia2SpanReadProgressChanged(dynamic_epoch))
            progress = 3;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

        Lufia2SpanFetch(registers, pc + 8u, 3u, true);
        Lufia2DecompApplyOperand(registers, 0x29u, 0xffu, false);
        Lufia2SpanAccountInstruction(cpu, 3u);
        Lufia2SpanFetch(registers, pc + 11u, 2u, true);
        Lufia2DecompWriteData(registers, 0x15u, 0x16u, registers->a, true);
        Lufia2SpanAccountInstruction(cpu, 4u);
        if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
            progress = 5;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

        Lufia2SpanFetch(registers, pc + 13u, 2u, true);
        Lufia2DecompWriteData(registers, 0x04u, 0x05u, 0u, true);
        registers->pc = 0x9130u;
        registers->cyclesUsed = 4u;
        Lufia2SpanAccountInstruction(cpu, 4u);
        if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
            progress = 6;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
        *tail_steps = progress ? 6 - progress : change_width ? -6 : -5;
        return change_width ? 27 : 24;
    }

    Lufia2SpanFetch(registers, pc, 2u, false);
    const uint16_t entry_index = Lufia2DecompReadData(registers, 0x04u, 0x05u, true);
    Lufia2DecompApplyOperand(registers, 0xa2u, entry_index, false);
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = 1;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 2u, 3u, true);
    const uint32_t entry = (bank | 0x0a7bu) + registers->x;
    const uint16_t entry_word = Lufia2DecompReadData(registers, entry, entry + 1u, true);
    Lufia2DecompApplyOperand(registers, 0xa9u, entry_word, false);
    const unsigned list_cycles = entry_index > 0x84u ? 6u : 5u;
    Lufia2SpanAccountInstruction(cpu, list_cycles);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = 2;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 5u, 3u, true);
    Lufia2DecompApplyOperand(registers, 0x29u, 0xffu, false);
    Lufia2SpanAccountInstruction(cpu, 3u);
    Lufia2SpanFetch(registers, pc + 8u, 1u, true);
    Lufia2DecompApplyOperand(registers, 0xa2u, registers->a, false);
    Lufia2SpanAccountInstruction(cpu, 2u);
    Lufia2SpanFetch(registers, pc + 9u, 1u, true);
    registers->write(registers->mem, registers->sp--, registers->db);
    Lufia2SpanAccountInstruction(cpu, 3u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 5;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 10u, 4u, true);
    const uint32_t class_address = 0x869165u + registers->x;
    const uint16_t palette_class = Lufia2DecompReadData(registers, class_address, class_address + 1u, true);
    Lufia2DecompApplyOperand(registers, 0xa9u, palette_class, false);
    Lufia2SpanAccountInstruction(cpu, 6u);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = 6;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 14u, 3u, true);
    Lufia2DecompApplyOperand(registers, 0x29u, 0xffu, false);
    Lufia2SpanAccountInstruction(cpu, 3u);
    for (unsigned shift = 0; shift < 5u; ++shift) {
        Lufia2SpanFetch(registers, pc + 17u + shift, 1u, true);
        registers->c = (registers->a & 0x8000u) != 0u;
        Lufia2DecompApplyOperand(registers, 0xa9u, (uint16_t)(registers->a << 1), false);
        Lufia2SpanAccountInstruction(cpu, 2u);
    }

    Lufia2SpanFetch(registers, pc + 22u, 1u, true);
    registers->c = false;
    Lufia2SpanAccountInstruction(cpu, 2u);
    Lufia2SpanFetch(registers, pc + 23u, 3u, true);
    Lufia2DecompApplyOperand(registers, 0x69u, 0xccf8u, false);
    Lufia2SpanAccountInstruction(cpu, 3u);
    Lufia2SpanFetch(registers, pc + 26u, 1u, true);
    Lufia2DecompApplyOperand(registers, 0xa2u, registers->a, false);
    Lufia2SpanAccountInstruction(cpu, 2u);

    Lufia2SpanFetch(registers, pc + 27u, 2u, true);
    const uint16_t destination = Lufia2DecompReadData(registers, 0x02u, 0x03u, true);
    Lufia2DecompApplyOperand(registers, 0xa0u, destination, false);
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = 16;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 29u, 3u, true);
    Lufia2DecompApplyOperand(registers, 0xa9u, 31u, false);
    registers->pc = 0x9150u;
    registers->cyclesUsed = 3u;
    Lufia2SpanAccountInstruction(cpu, 3u);
    *tail_steps = progress ? 17 - progress : -16;
    return 45u + list_cycles;
}

int Lufia2DecompRunMenuSlotPaletteAdvance(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                     uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    const bool finish = pc == 0x869162u;
    if ((!finish && pc != 0x869153u) || opcode != (finish ? 0xe2u : 0xabu) ||
        registers->e || registers->mf || registers->xf ||
        (!finish && (registers->dp || registers->d)) ||
        registers->sp < 0x1f00u || registers->sp > (finish ? 0x1ffcu : 0x1ffeu) ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < (finish ? 9u : 34u))
        return 0;

    unsigned offset;
    const unsigned length = finish ? 3u : 15u;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, length, &offset);
    const char *signature = finish ? "\x20\x6b" : "\xa5\x02\x18\x69\x20\x00\x85\x02\xe6\x04\xc6\x15\xd0\xce";
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, signature, length - 1u))
        return 0;

    if (finish) {
        Lufia2SpanFetch(registers, pc, 2u, false);
        registers->mf = true;
        Lufia2SpanAccountInstruction(cpu, 3u);
        Lufia2SpanFetch(registers, pc + 2u, 1u, true);
        uint16_t address = registers->read(registers->mem, ++registers->sp);
        address |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
        registers->k = registers->read(registers->mem, ++registers->sp);
        registers->pc = (uint16_t)(address + 1u);
        registers->cyclesUsed = 6u;
        Lufia2SpanAccountInstruction(cpu, 6u);
        *tail_steps = Lufia2SpanReadProgressChanged(dynamic_epoch) ? 0 : -1;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
        return 9;
    }

    Lufia2SpanFetch(registers, pc, 1u, false);
    registers->db = registers->read(registers->mem, ++registers->sp);
    registers->n = (registers->db & 0x80u) != 0u;
    registers->z = registers->db == 0u;
    Lufia2SpanAccountInstruction(cpu, 4u);
    long progress = Lufia2SpanReadProgressChanged(dynamic_epoch) ? 1 : 0;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 1u, 2u, true);
    const uint16_t destination = Lufia2DecompReadData(registers, 0x02u, 0x03u, true);
    Lufia2DecompApplyOperand(registers, 0xa9u, destination, false);
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = 2;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 3u, 1u, true);
    registers->c = false;
    Lufia2SpanAccountInstruction(cpu, 2u);
    Lufia2SpanFetch(registers, pc + 4u, 3u, true);
    Lufia2DecompApplyOperand(registers, 0x69u, 32u, false);
    Lufia2SpanAccountInstruction(cpu, 3u);
    Lufia2SpanFetch(registers, pc + 7u, 2u, true);
    Lufia2DecompWriteData(registers, 0x02u, 0x03u, registers->a, true);
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 5;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    for (unsigned phase = 0; phase < 2; ++phase) {
        const uint32_t counter = phase ? 0x15u : 0x04u;
        Lufia2SpanFetch(registers, pc + 9u + 2u * phase, 2u, true);
        Lufia2DecompModifyWram(registers, phase ? 0xc6u : 0xe6u, counter, counter + 1u, true);
        Lufia2SpanAccountInstruction(cpu, 7u);
        if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
            progress = 6u + phase;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    }
    Lufia2SpanFetch(registers, pc + 13u, 2u, true);
    registers->pc = registers->z ? 0x9162u : 0x9130u;
    registers->cyclesUsed = registers->z ? 2u : 3u;
    Lufia2SpanAccountInstruction(cpu, registers->cyclesUsed);
    *tail_steps = progress ? 8 - progress : -7;
    return 31u + registers->cyclesUsed;
}

int Lufia2DecompRunMenuWindowEdgeBoundaries(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                        uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    const bool begin = pc == 0x8281e6u;
    if ((!begin && pc != 0x82820au) || opcode != (begin ? 0xbeu : 0x60u) ||
        registers->e || registers->mf || registers->xf || (begin && (registers->dp || registers->d)) ||
        (!begin && (registers->sp < 0x1f00u || registers->sp > 0x1ffdu)) ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        !Lufia2DecompFrameRangeQuiet(pc, begin ? 0x8281f9u : 0x82820bu) ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < (begin ? 30u : 6u))
        return 0;

    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, begin ? 19u : 1u, &offset);
    if (!cart || (begin && Lufia2CodeDiffers(cart, offset + 1u, "\x7e\x82\x86\x5d\xaa\xa0\x00\x00"
        "\xa5\x56\x38\xe9\x04\x00\xf0\x13\x85\x5a", 18u)))
        return 0;

    if (!begin) {
        Lufia2SpanFetch(registers, pc, 1u, false);
        uint16_t address = registers->read(registers->mem, ++registers->sp);
        address |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
        registers->pc = (uint16_t)(address + 1u);
        registers->cyclesUsed = 6u;
        Lufia2SpanAccountInstruction(cpu, 6u);
        *tail_steps = Lufia2SpanReadProgressChanged(dynamic_epoch) ? 0 : -1;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
        return 6;
    }

    const unsigned table_index = 0x827eu + registers->y;
    const uint32_t source = (((uint32_t)registers->db << 16) + table_index) & 0xffffffu;
    const uint32_t high = (source + 1u) & 0xffffffu;
    if (!(Lufia2DecompIsWramByte(source) && Lufia2DecompIsWramByte(high)) &&
        !(Lufia2DecompIsLoRomDataByte(cart, source) && Lufia2DecompIsLoRomDataByte(cart, high)))
        return 0;

    Lufia2SpanFetch(registers, pc, 3u, false);
    const uint16_t tiles = Lufia2DecompReadData(registers, source, high, true);
    Lufia2DecompApplyOperand(registers, 0xa2u, tiles, false);
    const unsigned read_cycles = 5u + ((table_index >> 8) != 0x82u);
    Lufia2SpanAccountInstruction(cpu, read_cycles);
    long progress = Lufia2SpanReadProgressChanged(dynamic_epoch) ? 1 : 0;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 3u, 2u, true);
    Lufia2DecompWriteData(registers, 0x5du, 0x5eu, registers->x, true);
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 2;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 5u, 1u, true);
    Lufia2DecompApplyOperand(registers, 0xa2u, registers->a, false);
    Lufia2SpanAccountInstruction(cpu, 2u);
    Lufia2SpanFetch(registers, pc + 6u, 3u, true);
    Lufia2DecompApplyOperand(registers, 0xa0u, 0u, false);
    Lufia2SpanAccountInstruction(cpu, 3u);

    Lufia2SpanFetch(registers, pc + 9u, 2u, true);
    const uint16_t width = Lufia2DecompReadData(registers, 0x56u, 0x57u, true);
    Lufia2DecompApplyOperand(registers, 0xa9u, width, false);
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = 5;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 11u, 1u, true);
    registers->c = true;
    Lufia2SpanAccountInstruction(cpu, 2u);
    Lufia2SpanFetch(registers, pc + 12u, 3u, true);
    Lufia2DecompApplyOperand(registers, 0xe9u, 4u, false);
    Lufia2SpanAccountInstruction(cpu, 3u);

    Lufia2SpanFetch(registers, pc + 15u, 2u, true);
    if (registers->z) {
        registers->pc = 0x820au;
        registers->cyclesUsed = 3u;
        Lufia2SpanAccountInstruction(cpu, 3u);
        *tail_steps = progress ? 8 - progress : -7;
        return read_cycles + 21u;
    }
    Lufia2SpanAccountInstruction(cpu, 2u);
    Lufia2SpanFetch(registers, pc + 17u, 2u, true);
    Lufia2DecompWriteData(registers, 0x5au, 0x5bu, registers->a, true);
    registers->pc = 0x81f9u;
    registers->cyclesUsed = 4u;
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 9;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    *tail_steps = progress ? 9 - progress : -8;
    return read_cycles + 24u;
}

int Lufia2DecompRunMenuTileRecolor(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    const uint32_t address = 0x7e2800u + registers->x;
    if (pc != 0x8280e4u || opcode != 0xbfu || registers->e || registers->mf || registers->xf ||
        registers->dp || address >= 0x7effffu || registers->waiting || registers->stopped ||
        registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 28u)
        return 0;

    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 18u, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, "\x00\x28\x7e\x29\xff\xe3\x05\x5a"
        "\x9f\x00\x28\x7e\xe8\xe8\x88\xd0\xee", 17u))
        return 0;

    Lufia2SpanFetch(registers, pc, 4u, false);
    const uint16_t tile = Lufia2DecompReadData(registers, address, address + 1u, true);
    Lufia2DecompApplyOperand(registers, 0xa9u, tile, false);
    Lufia2SpanAccountInstruction(cpu, 6u);
    long progress = Lufia2SpanReadProgressChanged(dynamic_epoch) ? 1 : 0;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 4u, 3u, true);
    Lufia2DecompApplyOperand(registers, 0x29u, 0xe3ffu, false);
    Lufia2SpanAccountInstruction(cpu, 3u);
    Lufia2SpanFetch(registers, pc + 7u, 2u, true);
    const uint16_t palette = Lufia2DecompReadData(registers, 0x5au, 0x5bu, true);
    Lufia2DecompApplyOperand(registers, 0x09u, palette, false);
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = 3;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 9u, 4u, true);
    Lufia2DecompWriteData(registers, address, address + 1u, registers->a, true);
    Lufia2SpanAccountInstruction(cpu, 6u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 4;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    for (unsigned increment = 0; increment < 2; ++increment) {
        Lufia2SpanFetch(registers, pc + 13u + increment, 1u, true);
        Lufia2DecompApplyOperand(registers, 0xa2u, (uint16_t)(registers->x + 1u), false);
        Lufia2SpanAccountInstruction(cpu, 2u);
    }
    Lufia2SpanFetch(registers, pc + 15u, 1u, true);
    Lufia2DecompApplyOperand(registers, 0xa0u, (uint16_t)(registers->y - 1u), false);
    Lufia2SpanAccountInstruction(cpu, 2u);

    Lufia2SpanFetch(registers, pc + 16u, 2u, true);
    registers->pc = registers->z ? 0x80f6u : 0x80e4u;
    registers->cyclesUsed = registers->z ? 2u : 3u;
    Lufia2SpanAccountInstruction(cpu, registers->cyclesUsed);
    *tail_steps = progress ? 8 - progress : -7;
    return 25u + registers->cyclesUsed;
}

int Lufia2DecompRunMenuWindowEdgeTile(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                  uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    const uint32_t destination = 0x7e2000u + registers->x;
    if (pc != 0x8281f9u || opcode != 0xb1u || registers->e || registers->mf || registers->xf ||
        registers->dp || destination >= 0x7effffu || !cpu->ram || cpu->ram != g_snes->ram ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        !Lufia2DecompFrameRangeQuiet(0x8281f9u, 0x82820au) ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 34u)
        return 0;

    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 17u, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, "\x5d\x9f\x00\x20\x7e\xe8\xe8\x98\x49\x02\x00"
        "\xa8\xc6\x5a\xd0\xef", 16u))
        return 0;
    const unsigned base = cpu->ram[0x5du] | ((unsigned)cpu->ram[0x5eu] << 8);
    const uint32_t bank = (uint32_t)registers->db << 16;
    const uint32_t first = (bank + base + registers->y) & 0xffffffu;
    const uint32_t last = (first + 1u) & 0xffffffu;
    if (!(Lufia2DecompIsWramByte(first) && Lufia2DecompIsWramByte(last)) &&
        !(Lufia2DecompIsLoRomDataByte(cart, first) && Lufia2DecompIsLoRomDataByte(cart, last)))
        return 0;

    Lufia2SpanFetch(registers, pc, 2u, false);
    const uint16_t pointer = Lufia2DecompReadData(registers, 0x5du, 0x5eu, true);
    const uint32_t source = (bank + pointer + registers->y) & 0xffffffu;
    const uint16_t tile = Lufia2DecompReadData(registers, source, (source + 1u) & 0xffffffu, true);
    Lufia2DecompApplyOperand(registers, 0xa9u, tile, false);
    const unsigned read_cycles = 6u + ((pointer >> 8) != ((pointer + registers->y) >> 8));
    Lufia2SpanAccountInstruction(cpu, read_cycles);
    long progress = Lufia2SpanReadProgressChanged(dynamic_epoch) ? 1 : 0;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 2u, 4u, true);
    Lufia2DecompWriteData(registers, destination, destination + 1u, registers->a, true);
    Lufia2SpanAccountInstruction(cpu, 6u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 2;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    for (unsigned step = 0; step < 2; ++step) {
        Lufia2SpanFetch(registers, pc + 6u + step, 1u, true);
        Lufia2DecompApplyOperand(registers, 0xa2u, (uint16_t)(registers->x + 1u), false);
        Lufia2SpanAccountInstruction(cpu, 2u);
    }

    Lufia2SpanFetch(registers, pc + 8u, 1u, true);
    Lufia2DecompApplyOperand(registers, 0xa9u, registers->y, false);
    Lufia2SpanAccountInstruction(cpu, 2u);
    Lufia2SpanFetch(registers, pc + 9u, 3u, true);
    Lufia2DecompApplyOperand(registers, 0x49u, 2u, false);
    Lufia2SpanAccountInstruction(cpu, 3u);
    Lufia2SpanFetch(registers, pc + 12u, 1u, true);
    Lufia2DecompApplyOperand(registers, 0xa0u, registers->a, false);
    Lufia2SpanAccountInstruction(cpu, 2u);

    Lufia2SpanFetch(registers, pc + 13u, 2u, true);
    Lufia2DecompModifyWram(registers, 0xc6u, 0x5au, 0x5bu, true);
    Lufia2SpanAccountInstruction(cpu, 7u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 8;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    Lufia2SpanFetch(registers, pc + 15u, 2u, true);
    registers->pc = registers->z ? 0x820au : 0x81f9u;
    registers->cyclesUsed = registers->z ? 2u : 3u;
    Lufia2SpanAccountInstruction(cpu, registers->cyclesUsed);
    *tail_steps = progress ? 9 - progress : -8;
    return read_cycles + 24u + registers->cyclesUsed;
}

int Lufia2DecompRunMenuRecolorRow(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                             uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    if (pc != 0x8280f6u || opcode != 0xa5u || registers->e || registers->mf || registers->xf ||
        registers->dp || registers->waiting || registers->stopped || registers->irqWanted ||
        registers->nmiWanted || BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 23u)
        return 0;

    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 12u, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, "\x54\x18\x69\x40\x00\x85\x54\xc6\x58\xd0\xde", 11u))
        return 0;

    Lufia2SpanFetch(registers, pc, 2u, false);
    const uint16_t position = Lufia2DecompReadData(registers, 0x54u, 0x55u, true);
    Lufia2DecompApplyOperand(registers, 0xa9u, position, false);
    Lufia2SpanAccountInstruction(cpu, 4u);
    long progress = Lufia2SpanReadProgressChanged(dynamic_epoch) ? 1 : 0;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 2u, 1u, true);
    registers->c = false;
    Lufia2SpanAccountInstruction(cpu, 2u);
    Lufia2SpanFetch(registers, pc + 3u, 3u, true);
    Lufia2DecompApplyOperand(registers, 0x69u, 64u, false);
    Lufia2SpanAccountInstruction(cpu, 3u);

    Lufia2SpanFetch(registers, pc + 6u, 2u, true);
    Lufia2DecompWriteData(registers, 0x54u, 0x55u, registers->a, true);
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 4;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 8u, 2u, true);
    Lufia2DecompModifyWram(registers, 0xc6u, 0x58u, 0x59u, true);
    Lufia2SpanAccountInstruction(cpu, 7u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 5;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 10u, 2u, true);
    registers->pc = registers->z ? 0x8102u : 0x80e0u;
    registers->cyclesUsed = registers->z ? 2u : 3u;
    Lufia2SpanAccountInstruction(cpu, registers->cyclesUsed);
    *tail_steps = progress ? 6 - progress : -5;
    return 20u + registers->cyclesUsed;
}

int Lufia2DecompRunMenuRecolorColumns(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                 uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    if (pc != 0x8280e0u || opcode != 0xa4u || registers->e || registers->mf || registers->xf ||
        registers->dp || registers->waiting || registers->stopped || registers->irqWanted ||
        registers->nmiWanted || BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 8u)
        return 0;

    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 4u, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, "\x56\xa6\x54", 3u))
        return 0;

    Lufia2SpanFetch(registers, pc, 2u, false);
    const uint16_t columns = Lufia2DecompReadData(registers, 0x56u, 0x57u, true);
    Lufia2DecompApplyOperand(registers, 0xa0u, columns, false);
    Lufia2SpanAccountInstruction(cpu, 4u);
    const bool read_progress = Lufia2SpanReadProgressChanged(dynamic_epoch);
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 2u, 2u, true);
    const uint16_t position = Lufia2DecompReadData(registers, 0x54u, 0x55u, true);
    Lufia2DecompApplyOperand(registers, 0xa2u, position, false);
    registers->pc = 0x80e4u;
    registers->cyclesUsed = 4u;
    Lufia2SpanAccountInstruction(cpu, 4u);
    *tail_steps = Lufia2SpanReadProgressChanged(dynamic_epoch) ? 0 : read_progress ? 1 : -1;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    return 8;
}

int Lufia2DecompRunMenuRecolorSetup(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                               uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    if (pc != 0x8280cau || opcode != 0x85u || registers->e || registers->mf || registers->xf ||
        registers->dp || registers->waiting || registers->stopped || registers->irqWanted ||
        registers->nmiWanted || BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 42u)
        return 0;

    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 22u, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, "\x54\x64\x56\x64\x58\x98\xeb\x0a\x0a"
        "\x85\x5a\x8a\xe2\x20\x85\x58\xeb\x85\x56\xc2\x20", 21u))
        return 0;

    long progress = 0;
    for (unsigned word = 0; word < 3u; ++word) {
        const uint32_t destination = 0x54u + word * 2u;
        Lufia2SpanFetch(registers, pc + word * 2u, 2u, word != 0);
        Lufia2DecompWriteData(registers, destination, destination + 1u, word ? 0u : registers->a, true);
        Lufia2SpanAccountInstruction(cpu, 4u);
        if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
            progress = word + 1u;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    }

    Lufia2SpanFetch(registers, pc + 6u, 1u, true);
    Lufia2DecompApplyOperand(registers, 0xa9u, registers->y, false);
    Lufia2SpanAccountInstruction(cpu, 2u);
    Lufia2SpanFetch(registers, pc + 7u, 1u, true);
    Lufia2SpanExchangeAccumulatorBytes(registers);
    Lufia2SpanAccountInstruction(cpu, 3u);
    for (unsigned shift = 0; shift < 2u; ++shift) {
        Lufia2SpanFetch(registers, pc + 8u + shift, 1u, true);
        registers->c = (registers->a & 0x8000u) != 0;
        Lufia2DecompApplyOperand(registers, 0xa9u, (uint16_t)(registers->a << 1), false);
        Lufia2SpanAccountInstruction(cpu, 2u);
    }

    Lufia2SpanFetch(registers, pc + 10u, 2u, true);
    Lufia2DecompWriteData(registers, 0x5au, 0x5bu, registers->a, true);
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 8;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 12u, 1u, true);
    Lufia2DecompApplyOperand(registers, 0xa9u, registers->x, false);
    Lufia2SpanAccountInstruction(cpu, 2u);
    Lufia2SpanFetch(registers, pc + 13u, 2u, true);
    registers->mf = true;
    Lufia2SpanAccountInstruction(cpu, 3u);

    Lufia2SpanFetch(registers, pc + 15u, 2u, true);
    registers->write(registers->mem, 0x58u, (uint8_t)registers->a);
    Lufia2SpanAccountInstruction(cpu, 3u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 11;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 17u, 1u, true);
    Lufia2SpanExchangeAccumulatorBytes(registers);
    Lufia2SpanAccountInstruction(cpu, 3u);
    Lufia2SpanFetch(registers, pc + 18u, 2u, true);
    registers->write(registers->mem, 0x56u, (uint8_t)registers->a);
    Lufia2SpanAccountInstruction(cpu, 3u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 13;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 20u, 2u, true);
    registers->mf = false;
    registers->pc = 0x80e0u;
    registers->cyclesUsed = 3u;
    Lufia2SpanAccountInstruction(cpu, 3u);
    *tail_steps = progress ? 14 - progress : -13;
    return 42;
}

int Lufia2DecompRunMenuRecolorRedraw(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    const bool returning = pc == 0x82810bu;
    if ((!returning && pc != 0x828102u) || opcode != (returning ? 0xc2u : 0xe2u) ||
        registers->e || registers->mf != returning || registers->xf || registers->dp ||
        registers->sp < 0x1f02u || registers->sp > (returning ? 0x1ffdu : 0x1fffu) ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < (returning ? 9u : 16u))
        return 0;

    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, returning ? 3u : 9u, &offset);
    if (!cart || (returning ? Lufia2CodeDiffers(cart, offset + 1u, "\x20\x60", 2u) :
        Lufia2CodeDiffers(cart, offset + 1u, "\x20\xa9\x20\x04\x74\x20\xc2\x93", 8u)))
        return 0;

    Lufia2SpanFetch(registers, pc, 2u, false);
    registers->mf = !returning;
    Lufia2SpanAccountInstruction(cpu, 3u);
    if (returning) {
        Lufia2SpanFetch(registers, pc + 2u, 1u, true);
        uint16_t address = registers->read(registers->mem, ++registers->sp);
        address |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
        registers->pc = (uint16_t)(address + 1u);
        registers->cyclesUsed = 6u;
        Lufia2SpanAccountInstruction(cpu, 6u);
        *tail_steps = Lufia2SpanReadProgressChanged(dynamic_epoch) ? 0 : -1;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
        return 9;
    }

    Lufia2SpanFetch(registers, pc + 2u, 2u, true);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x20u, true);
    Lufia2SpanAccountInstruction(cpu, 2u);

    Lufia2SpanFetch(registers, pc + 4u, 2u, true);
    Lufia2DecompModifyWram(registers, 0x04u, 0x74u, 0x75u, false);
    Lufia2SpanAccountInstruction(cpu, 5u);
    const bool redraw_progress = Lufia2SpanProgressChanged(dynamic_epoch, write_epoch);
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 6u, 3u, true);
    registers->write(registers->mem, registers->sp--, 0x81u);
    registers->write(registers->mem, registers->sp--, 0x0au);
    registers->pc = 0x93c2u;
    registers->cyclesUsed = 6u;
    Lufia2SpanAccountInstruction(cpu, 6u);
    const bool call_progress = Lufia2SpanProgressChanged(dynamic_epoch, write_epoch);
    *tail_steps = call_progress ? 0 : redraw_progress ? 1 : -3;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    return 16;
}

int Lufia2DecompRunMenuSlideTick(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                            uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    if (pc != 0x828afau || opcode != 0xc6u || registers->e || !registers->mf ||
        registers->dp || registers->waiting || registers->stopped || registers->irqWanted ||
        registers->nmiWanted || BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 8u)
        return 0;

    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 4u, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, "\xed\xd0\x08", 3u))
        return 0;

    Lufia2SpanFetch(registers, pc, 2u, false);
    Lufia2DecompModifyWram(registers, 0xc6u, 0xedu, 0xeeu, false);
    Lufia2SpanAccountInstruction(cpu, 5u);
    const bool counter_progress = Lufia2SpanProgressChanged(dynamic_epoch, write_epoch);
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 2u, 2u, true);
    registers->pc = registers->z ? 0x8afeu : 0x8b06u;
    registers->cyclesUsed = registers->z ? 2u : 3u;
    Lufia2SpanAccountInstruction(cpu, registers->cyclesUsed);
    *tail_steps = counter_progress ? 1 : -1;
    return 5u + registers->cyclesUsed;
}

int Lufia2DecompRunMenuSlideRestart(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    if (pc != 0x828afeu || opcode != 0xa9u || registers->e || !registers->mf ||
        registers->dp || registers->sp < 0x1f03u || registers->sp > 0x1fffu ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 13u)
        return 0;

    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 8u, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, "\x10\x85\xed\x22\x55\x8b\x86", 7u))
        return 0;

    Lufia2SpanFetch(registers, pc, 2u, false);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x10u, true);
    Lufia2SpanAccountInstruction(cpu, 2u);

    Lufia2SpanFetch(registers, pc + 2u, 2u, true);
    registers->write(registers->mem, 0xedu, 0x10u);
    Lufia2SpanAccountInstruction(cpu, 3u);
    const bool restart_progress = Lufia2SpanProgressChanged(dynamic_epoch, write_epoch);
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 4u, 4u, true);
    registers->write(registers->mem, registers->sp--, registers->k);
    registers->write(registers->mem, registers->sp--, 0x8bu);
    registers->write(registers->mem, registers->sp--, 0x05u);
    registers->k = 0x86u;
    registers->pc = 0x8b55u;
    registers->cyclesUsed = 8u;
    Lufia2SpanAccountInstruction(cpu, 8u);
    const bool call_progress = Lufia2SpanProgressChanged(dynamic_epoch, write_epoch);
    *tail_steps = call_progress ? 0 : restart_progress ? 1 : -2;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    return 13;
}

int Lufia2DecompRunMenuLayerTransfer(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                  uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    const bool save = pc == 0x828353u;
    if ((!save && pc != 0x828378u) || opcode != 0xbdu || registers->e || registers->mf || registers->xf ||
        registers->db != 0x7eu || registers->x >= 0x800u || (registers->x & 1u) ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 36u)
        return 0;

    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 19u, &offset);
    const char *signature = save ? "\x00\x20\x9d\xc0\x83\xbd\x00\x30\x9d\xc0\x8b\xe8\xe8\xe0\x00\x08\xd0\xed" :
        "\xc0\x83\x9d\x00\x20\xbd\xc0\x8b\x9d\x00\x30\xe8\xe8\xe0\x00\x08\xd0\xed";
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, signature, 18u))
        return 0;

    const unsigned read_cycles = 5u + (registers->x >= (save ? 0x100u : 0x40u));
    long progress = 0;
    for (unsigned layer = 0; layer < 2u; ++layer) {
        const uint32_t visible = 0x7e2000u + layer * 0x1000u + registers->x;
        const uint32_t backup = 0x7e83c0u + layer * 0x800u + registers->x;
        const uint32_t source = save ? visible : backup;
        const uint32_t destination = save ? backup : visible;
        const uint32_t instruction = pc + layer * 6u;

        Lufia2SpanFetch(registers, instruction, 3u, layer != 0u);
        const uint16_t tile = Lufia2DecompReadData(registers, source, source + 1u, true);
        Lufia2DecompApplyOperand(registers, 0xa9u, tile, false);
        Lufia2SpanAccountInstruction(cpu, read_cycles);
        if (Lufia2SpanReadProgressChanged(dynamic_epoch))
            progress = layer * 2u + 1u;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

        Lufia2SpanFetch(registers, instruction + 3u, 3u, true);
        Lufia2DecompWriteData(registers, destination, destination + 1u, tile, true);
        Lufia2SpanAccountInstruction(cpu, 7u);
        if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
            progress = layer * 2u + 2u;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    }

    for (unsigned increment = 0; increment < 2u; ++increment) {
        Lufia2SpanFetch(registers, pc + 12u + increment, 1u, true);
        Lufia2DecompApplyOperand(registers, 0xa2u, (uint16_t)(registers->x + 1u), false);
        Lufia2SpanAccountInstruction(cpu, 2u);
    }
    Lufia2SpanFetch(registers, pc + 14u, 3u, true);
    Lufia2DecompApplyOperand(registers, 0xe0u, 0x0800u, false);
    Lufia2SpanAccountInstruction(cpu, 3u);

    Lufia2SpanFetch(registers, pc + 17u, 2u, true);
    registers->pc = (uint16_t)(registers->z ? pc + 19u : pc);
    registers->cyclesUsed = registers->z ? 2u : 3u;
    Lufia2SpanAccountInstruction(cpu, registers->cyclesUsed);
    *tail_steps = progress ? 8 - progress : -7;
    return read_cycles * 2u + 21u + registers->cyclesUsed;
}

int Lufia2DecompRunMenuLayerFrame(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                              uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    const bool begin = pc == 0x828345u || pc == 0x82836au;
    if ((!begin && pc != 0x828366u && pc != 0x82838bu) ||
        opcode != (begin ? 0xc2u : 0xabu) || registers->e || registers->mf != begin || registers->xf ||
        registers->sp < (begin ? 0x1f02u : 0x1f00u) || registers->sp > (begin ? 0x1fffu : 0x1ffcu) ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < (begin ? 24u : 13u))
        return 0;

    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, begin ? 14u : 4u, &offset);
    if (!cart || (begin ? Lufia2CodeDiffers(cart, offset + 1u, "\x20\x8b\xe2\x20\xa9\x7e\x48\xab\xc2\x20\xa2\x00\x00", 13u) :
        Lufia2CodeDiffers(cart, offset + 1u, "\xe2\x20\x60", 3u)))
        return 0;

    if (!begin) {
        Lufia2SpanFetch(registers, pc, 1u, false);
        registers->db = registers->read(registers->mem, ++registers->sp);
        registers->z = registers->db == 0u;
        registers->n = (registers->db & 0x80u) != 0u;
        Lufia2SpanAccountInstruction(cpu, 4u);
        const bool bank_progress = Lufia2SpanReadProgressChanged(dynamic_epoch);
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

        Lufia2SpanFetch(registers, pc + 1u, 2u, true);
        registers->mf = true;
        Lufia2SpanAccountInstruction(cpu, 3u);
        Lufia2SpanNearReturn(registers, cpu, pc + 3u);
        *tail_steps = Lufia2SpanReadProgressChanged(dynamic_epoch) ? 0 : bank_progress ? 2 : -2;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
        return 13;
    }

    Lufia2SpanFetch(registers, pc, 2u, false);
    registers->mf = false;
    Lufia2SpanAccountInstruction(cpu, 3u);
    Lufia2SpanFetch(registers, pc + 2u, 1u, true);
    registers->write(registers->mem, registers->sp--, registers->db);
    Lufia2SpanAccountInstruction(cpu, 3u);
    long progress = Lufia2SpanProgressChanged(dynamic_epoch, write_epoch) ? 2 : 0;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 3u, 2u, true);
    registers->mf = true;
    Lufia2SpanAccountInstruction(cpu, 3u);
    Lufia2SpanFetch(registers, pc + 5u, 2u, true);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x7eu, true);
    Lufia2SpanAccountInstruction(cpu, 2u);

    Lufia2SpanFetch(registers, pc + 7u, 1u, true);
    registers->write(registers->mem, registers->sp--, (uint8_t)registers->a);
    Lufia2SpanAccountInstruction(cpu, 3u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 5;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 8u, 1u, true);
    registers->db = registers->read(registers->mem, ++registers->sp);
    registers->z = registers->db == 0u;
    registers->n = (registers->db & 0x80u) != 0u;
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = 6;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 9u, 2u, true);
    registers->mf = false;
    Lufia2SpanAccountInstruction(cpu, 3u);
    Lufia2SpanFetch(registers, pc + 11u, 3u, true);
    Lufia2DecompApplyOperand(registers, 0xa2u, 0u, false);
    registers->pc = (uint16_t)(pc + 14u);
    registers->cyclesUsed = 3u;
    Lufia2SpanAccountInstruction(cpu, 3u);
    *tail_steps = progress ? 8 - progress : -7;
    return 24;
}

#include "spell_record_spans.h"

#include "native_rom_control.h"
#include "native_span_support.h"
#include "rom_code_guard.h"

static bool SpellRecordReady(const Interp816 *registers, unsigned step_budget,
    bool byte_accumulator, uint32_t first, uint32_t end) {
    return !registers->e && registers->mf == byte_accumulator && !registers->xf &&
        step_budget && !registers->waiting && !registers->stopped && !registers->nmiWanted &&
        !registers->irqWanted && Lufia2DecompFrameRangeQuiet(first, end);
}

int Lufia2DecompRunSpellRecordCopy(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count) {
    switch (pc) {
    case 0x81f422u: case 0x81f425u: case 0x81f429u: case 0x81f42au: case 0x81f42bu: case 0x81f42eu:
    case 0x81f430u: case 0x81f431u: case 0x81f435u:
    case 0x81f436u: case 0x81f439u: case 0x81f43du: case 0x81f43eu: case 0x81f43fu: case 0x81f442u:
        break;
    default: return 0;
    }
    const bool name = pc < 0x81f430u;
    const bool terminate = pc >= 0x81f430u && pc < 0x81f436u;
    const uint32_t first_pc = name ? 0x81f422u : terminate ? 0x81f430u : 0x81f436u;
    const uint32_t end_pc = name ? 0x81f430u : terminate ? 0x81f436u : 0x81f444u;
    if (!SpellRecordReady(registers, step_budget, true, first_pc, end_pc))
        return 0;
    const Cart *cart = NativeSpanRom(registers, pc, opcode, 0x81f422u,
        "\xb9\x00\x00\x9f\x77\x0b\x00\xc8\xe8\xe0\x08\x00\xd0\xf2"
        "\x7b\x9f\x77\x0b\x00\xe8"
        "\xb9\x00\x00\x9f\x77\x0b\x00\xc8\xe8\xe0\x14\x00\xd0\xf2", 34u);
    if (!cart)
        return 0;
    const uint32_t bank = (uint32_t)registers->db << 16;
    const uint16_t limit = name ? 8u : 20u;
    NativeSpanState span = BeginNativeSpan(cpu, step_budget);
    switch (pc) {
    case 0x81f422u: case 0x81f436u: goto load_byte;
    case 0x81f425u: case 0x81f439u: goto store_byte;
    case 0x81f429u: case 0x81f43du: goto advance_source;
    case 0x81f42au: case 0x81f43eu: goto advance_destination;
    case 0x81f42bu: case 0x81f43fu: goto compare_end;
    case 0x81f42eu: case 0x81f442u: goto repeat_copy;
    case 0x81f430u: goto load_terminator;
    case 0x81f431u: goto store_terminator;
    case 0x81f435u: goto skip_terminator;
    default: return 0;
    }
load_byte:
    {
        const uint32_t address = bank + registers->y;
        const unsigned cycles = 4u + (registers->y >= 0x100u);
        if (!NativeSpanClockAllows(&span, cpu, cycles) ||
            (!Lufia2DecompIsWramByte(address) && !Lufia2DecompIsLoRomDataByte(cart, address | 0x800000u)))
            goto finished;
        Lufia2SpanFetch(registers, first_pc, 3u, span.instructions != 0u);
        Lufia2DecompApplyOperand(registers, 0xa9u, registers->read(registers->mem, address), true);
        NativeSpanStep(&span, registers, cpu, cycles, (uint16_t)(first_pc + 3u));
        NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    }
store_byte:
    if (!NativeSpanClockAllows(&span, cpu, 5u) || !Lufia2DecompIsWramByte(0x0b77u + registers->x))
        goto finished;
    Lufia2SpanFetch(registers, first_pc + 3u, 4u, span.instructions != 0u);
    registers->write(registers->mem, 0x0b77u + registers->x, (uint8_t)registers->a);
    NativeSpanStep(&span, registers, cpu, 5u, (uint16_t)(first_pc + 7u));
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
advance_source:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, first_pc + 7u, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa0u, (uint16_t)(registers->y + 1u), false);
    NativeSpanStep(&span, registers, cpu, 2u, (uint16_t)(first_pc + 8u));
advance_destination:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, first_pc + 8u, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, (uint16_t)(registers->x + 1u), false);
    NativeSpanStep(&span, registers, cpu, 2u, (uint16_t)(first_pc + 9u));
compare_end:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, first_pc + 9u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xe0u, limit, false);
    NativeSpanStep(&span, registers, cpu, 3u, (uint16_t)(first_pc + 12u));
repeat_copy:
    {
        const bool repeat = !registers->z;
        const unsigned cycles = repeat ? 3u : 2u;
        if (!NativeSpanClockAllows(&span, cpu, cycles)) goto finished;
        Lufia2SpanFetch(registers, first_pc + 12u, 2u, span.instructions != 0u);
        NativeSpanStep(&span, registers, cpu, cycles, (uint16_t)(repeat ? first_pc : end_pc));
        if (repeat && ++span.slots < 8u) goto load_byte;
    }
    goto finished;
load_terminator:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x81f430u, 1u, span.instructions != 0u);
    Lufia2DecompRunTransferOrFlags(registers, 0x7bu);
    NativeSpanStep(&span, registers, cpu, 2u, 0xf431u);
store_terminator:
    if (!NativeSpanClockAllows(&span, cpu, 5u) || !Lufia2DecompIsWramByte(0x0b77u + registers->x))
        goto finished;
    Lufia2SpanFetch(registers, 0x81f431u, 4u, span.instructions != 0u);
    registers->write(registers->mem, 0x0b77u + registers->x, (uint8_t)registers->a);
    NativeSpanStep(&span, registers, cpu, 5u, 0xf435u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
skip_terminator:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x81f435u, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, (uint16_t)(registers->x + 1u), false);
    NativeSpanStep(&span, registers, cpu, 2u, 0xf436u);
finished:
    return CompleteNativeSpan(&span, step_count);
}

int Lufia2DecompRunSpellRecordFrame(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count) {
    bool wide;
    switch (pc) {
    case 0x81f414u: case 0x81f415u: case 0x81f417u: case 0x81f418u: case 0x81f419u:
    case 0x81f41cu: case 0x81f41fu: case 0x81f444u: case 0x81f445u: case 0x81f446u: case 0x81f45du:
        wide = false;
        break;
    case 0x81f448u: case 0x81f44bu: case 0x81f44eu: case 0x81f44fu: case 0x81f450u:
    case 0x81f454u: case 0x81f455u: case 0x81f458u: case 0x81f45bu:
        wide = true;
        break;
    default: return 0;
    }
    const bool pointer = pc >= 0x81f446u;
    const bool restore_bank = pc == 0x81f444u || pc == 0x81f445u;
    const bool load_index = pc == 0x81f41cu || pc == 0x81f41fu;
    const uint32_t first_pc = pointer ? 0x81f446u : restore_bank ? 0x81f444u : load_index ? 0x81f41cu : 0x81f414u;
    const uint32_t end_pc = pointer ? 0x81f45eu : restore_bank ? 0x81f446u : load_index ? 0x81f422u : 0x81f41cu;
    if (!SpellRecordReady(registers, step_budget, !wide, first_pc, end_pc))
        return 0;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 1u, &offset);
    const unsigned delta = (pc & 0xffffu) - 0xf414u;
    if (!cart || offset < delta) return 0;
    const unsigned first = offset - delta;
    if (cart->romSize < first + 0x4au ||
        Lufia2CodeDiffers(cart, first, "\x8b\xa9\x95\x48\xab\x20\x46\xf4\xac\x0d\x0a\xa2\x00\x00", 14u) ||
        Lufia2CodeDiffers(cart, first + 0x30u,
            "\xab\x6b\xc2\x20\xad\x0b\x0a\x29\xff\x00\x0a\xaa\xbf\x5b\xfa\x95"
            "\x18\x69\x5b\xfa\x8d\x0d\x0a\xe2\x20\x60", 26u))
        return 0;
    const uint32_t bank = (uint32_t)registers->db << 16;
    if ((pointer || load_index) &&
        (!Lufia2DecompIsWramByte(bank + 0x0a0bu) || !Lufia2DecompIsWramByte(bank + 0x0a0eu)))
        return 0;
    NativeSpanState span = BeginNativeSpan(cpu, step_budget);
    switch (pc) {
    case 0x81f414u: goto save_bank;
    case 0x81f415u: goto load_bank;
    case 0x81f417u: goto push_bank;
    case 0x81f418u: case 0x81f444u: goto pull_bank;
    case 0x81f419u: goto call_pointer;
    case 0x81f41cu: goto load_source;
    case 0x81f41fu: goto clear_index;
    case 0x81f445u: goto return_long;
    case 0x81f446u: goto widen;
    case 0x81f448u: goto load_spell;
    case 0x81f44bu: goto mask_spell;
    case 0x81f44eu: goto double_spell;
    case 0x81f44fu: goto select_spell;
    case 0x81f450u: goto load_offset;
    case 0x81f454u: goto clear_carry;
    case 0x81f455u: goto add_base;
    case 0x81f458u: goto store_pointer;
    case 0x81f45bu: goto narrow;
    case 0x81f45du: goto return_short;
    default: return 0;
    }
save_bank:
    if (!NativeSpanClockAllows(&span, cpu, 3u) || registers->sp < 0x1f01u || registers->sp > 0x1fffu)
        goto finished;
    Lufia2SpanFetch(registers, 0x81f414u, 1u, span.instructions != 0u);
    registers->write(registers->mem, registers->sp--, registers->db);
    NativeSpanStep(&span, registers, cpu, 3u, 0xf415u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
load_bank:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x81f415u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x95u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xf417u);
push_bank:
    if (!NativeSpanClockAllows(&span, cpu, 3u) || registers->sp < 0x1f01u || registers->sp > 0x1fffu)
        goto finished;
    Lufia2SpanFetch(registers, 0x81f417u, 1u, span.instructions != 0u);
    registers->write(registers->mem, registers->sp--, (uint8_t)registers->a);
    NativeSpanStep(&span, registers, cpu, 3u, 0xf418u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
pull_bank:
    if (!NativeSpanClockAllows(&span, cpu, 4u) || registers->sp < 0x1f00u || registers->sp > 0x1ffeu)
        goto finished;
    Lufia2SpanFetch(registers, restore_bank ? 0x81f444u : 0x81f418u, 1u, span.instructions != 0u);
    registers->db = registers->read(registers->mem, ++registers->sp);
    registers->n = (registers->db & 0x80u) != 0u;
    registers->z = registers->db == 0u;
    NativeSpanStep(&span, registers, cpu, 4u, restore_bank ? 0xf445u : 0xf419u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    if (restore_bank) goto return_long;
    goto finished;
call_pointer:
    if (!NativeSpanClockAllows(&span, cpu, 6u) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    {
        const int cycles = Lufia2DecompRunDirectCallWithWidths(registers, pc, opcode, 0x81f446u, false, true, false);
        if (!cycles) goto finished;
        NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
        NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    }
    goto finished;
load_source:
    if (!NativeSpanClockAllows(&span, cpu, 5u)) goto finished;
    Lufia2SpanFetch(registers, 0x81f41cu, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa0u,
        Lufia2DecompReadData(registers, bank + 0x0a0du, bank + 0x0a0eu, true), false);
    NativeSpanStep(&span, registers, cpu, 5u, 0xf41fu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
clear_index:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, 0x81f41fu, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, 0u, false);
    NativeSpanStep(&span, registers, cpu, 3u, 0xf422u);
    goto finished;
widen:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, 0x81f446u, 2u, span.instructions != 0u);
    registers->mf = false;
    NativeSpanStep(&span, registers, cpu, 3u, 0xf448u);
load_spell:
    if (!NativeSpanClockAllows(&span, cpu, 5u)) goto finished;
    Lufia2SpanFetch(registers, 0x81f448u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u,
        Lufia2DecompReadData(registers, bank + 0x0a0bu, bank + 0x0a0cu, true), false);
    NativeSpanStep(&span, registers, cpu, 5u, 0xf44bu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
mask_spell:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, 0x81f44bu, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x29u, 0x00ffu, false);
    NativeSpanStep(&span, registers, cpu, 3u, 0xf44eu);
double_spell:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x81f44eu, 1u, span.instructions != 0u);
    {
        const uint16_t value = registers->a;
        registers->c = (value & 0x8000u) != 0u;
        Lufia2DecompApplyOperand(registers, 0xa9u, (uint16_t)(value << 1), false);
    }
    NativeSpanStep(&span, registers, cpu, 2u, 0xf44fu);
select_spell:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x81f44fu, 1u, span.instructions != 0u);
    Lufia2DecompRunTransferOrFlags(registers, 0xaau);
    NativeSpanStep(&span, registers, cpu, 2u, 0xf450u);
load_offset:
    {
        const uint32_t address = 0x95fa5bu + registers->x;
        if (!NativeSpanClockAllows(&span, cpu, 6u) ||
            (!Lufia2DecompIsWramByte(address) && !Lufia2DecompIsLoRomDataByte(cart, address)) ||
            (!Lufia2DecompIsWramByte(address + 1u) && !Lufia2DecompIsLoRomDataByte(cart, address + 1u)))
            goto finished;
        Lufia2SpanFetch(registers, 0x81f450u, 4u, span.instructions != 0u);
        Lufia2DecompApplyOperand(registers, 0xa9u,
            Lufia2DecompReadData(registers, address, address + 1u, true), false);
        NativeSpanStep(&span, registers, cpu, 6u, 0xf454u);
        NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    }
clear_carry:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x81f454u, 1u, span.instructions != 0u);
    Lufia2DecompRunTransferOrFlags(registers, 0x18u);
    NativeSpanStep(&span, registers, cpu, 2u, 0xf455u);
add_base:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, 0x81f455u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x69u, 0xfa5bu, false);
    NativeSpanStep(&span, registers, cpu, 3u, 0xf458u);
store_pointer:
    if (!NativeSpanClockAllows(&span, cpu, 5u)) goto finished;
    Lufia2SpanFetch(registers, 0x81f458u, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, bank + 0x0a0du, bank + 0x0a0eu, registers->a, true);
    NativeSpanStep(&span, registers, cpu, 5u, 0xf45bu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
narrow:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, 0x81f45bu, 2u, span.instructions != 0u);
    registers->mf = true;
    NativeSpanStep(&span, registers, cpu, 3u, 0xf45du);
return_short:
    NativeSpanFinishNearReturn(&span, registers, cpu, 0x81f45du, &dynamic_epoch, &write_epoch);
    goto finished;
return_long:
    if (!NativeSpanClockAllows(&span, cpu, 6u) || registers->sp < 0x1f00u || registers->sp > 0x1ffcu)
        goto finished;
    Lufia2SpanFetch(registers, 0x81f445u, 1u, span.instructions != 0u);
    {
        uint16_t address = registers->read(registers->mem, ++registers->sp);
        address |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
        registers->k = registers->read(registers->mem, ++registers->sp);
        NativeSpanStep(&span, registers, cpu, 6u, (uint16_t)(address + 1u));
        NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    }
finished:
    return CompleteNativeSpan(&span, step_count);
}

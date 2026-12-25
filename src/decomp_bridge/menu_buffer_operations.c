#include "menu_buffer_operations.h"

#include "native_rom_control.h"
#include "native_span_support.h"
#include "rom_code_guard.h"

static int RunMenuMultiplyStep(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    const uint32_t bank = (uint32_t)registers->db << 16;
    if (pc != 0x82800du || opcode != 0x6eu || registers->e || registers->mf || registers->xf ||
        !Lufia2DecompIsWramByte(bank + 0x1570u) ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 48u)
        return 0;

    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 24u, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u,
        "\x72\x15\x90\x0a\xad\x76\x15\x18\x6d\x70\x15\x8d\x76\x15"
        "\x6e\x76\x15\x6e\x74\x15\xca\xd0\xe8", 23u))
        return 0;

    Lufia2SpanFetch(registers, pc, 3u, false);
    Lufia2DecompModifyWram(registers, 0x6eu, bank + 0x1572u, bank + 0x1573u, true);
    Lufia2SpanAccountInstruction(cpu, 8u);
    long progress = (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch)) ? 1 : 0;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 3u, 2u, true);
    const bool add = registers->c;
    Lufia2SpanAccountInstruction(cpu, add ? 2u : 3u);
    if (add) {
        Lufia2SpanFetch(registers, pc + 5u, 3u, true);
        const uint16_t high = Lufia2DecompReadData(registers, bank + 0x1576u, bank + 0x1577u, true);
        Lufia2DecompApplyOperand(registers, 0xa9u, high, false);
        Lufia2SpanAccountInstruction(cpu, 5u);
        if (Lufia2SpanReadProgressChanged(dynamic_epoch))
            progress = 3;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

        Lufia2SpanFetch(registers, pc + 8u, 1u, true);
        registers->c = false;
        Lufia2SpanAccountInstruction(cpu, 2u);

        Lufia2SpanFetch(registers, pc + 9u, 3u, true);
        const uint16_t factor = Lufia2DecompReadData(registers, bank + 0x1570u, bank + 0x1571u, true);
        Lufia2DecompApplyOperand(registers, 0x69u, factor, false);
        Lufia2SpanAccountInstruction(cpu, 5u);
        if (Lufia2SpanReadProgressChanged(dynamic_epoch))
            progress = 5;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

        Lufia2SpanFetch(registers, pc + 12u, 3u, true);
        Lufia2DecompWriteData(registers, bank + 0x1576u, bank + 0x1577u, registers->a, true);
        Lufia2SpanAccountInstruction(cpu, 5u);
        if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
            progress = 6;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    }

    const long instructions = add ? 10 : 6;
    for (unsigned word = 0; word < 2; ++word) {
        const uint32_t product = bank + 0x1576u - word * 2u;
        Lufia2SpanFetch(registers, pc + 15u + word * 3u, 3u, true);
        Lufia2DecompModifyWram(registers, 0x6eu, product, product + 1u, true);
        Lufia2SpanAccountInstruction(cpu, 8u);
        if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
            progress = instructions - 3 + word;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    }

    Lufia2SpanFetch(registers, pc + 21u, 1u, true);
    Lufia2DecompApplyOperand(registers, 0xa2u, (uint16_t)(registers->x - 1u), false);
    Lufia2SpanAccountInstruction(cpu, 2u);

    Lufia2SpanFetch(registers, pc + 22u, 2u, true);
    registers->pc = registers->z ? 0x8025u : 0x800du;
    registers->cyclesUsed = registers->z ? 2u : 3u;
    Lufia2SpanAccountInstruction(cpu, registers->cyclesUsed);
    *tail_steps = progress ? instructions - progress : 1 - instructions;
    return (add ? 45u : 29u) + registers->cyclesUsed;
}

static int RunMenuMultiplyFrame(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
     uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    const bool entering = pc == 0x828000u;
    const uint32_t bank = (uint32_t)registers->db << 16;
    if ((!entering && pc != 0x828025u) || opcode != (entering ? 0xdau : 0x28u) ||
        registers->e || registers->sp < 0x1f03u || registers->sp > (entering ? 0x1fffu : 0x1ff9u) ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < (entering ? 23u : 15u))
        return 0;

    unsigned offset;
    const unsigned length = entering ? 13u : 3u;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, length, &offset);
    const char *signature = entering ? "\x08\xc2\x30\x9c\x74\x15\x9c\x76\x15\xa2\x10\x00" : "\xfa\x6b";
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, signature, length - 1u))
        return 0;

    long progress = 0;
    if (entering) {
        if (!Lufia2DecompIsWramByte(bank + 0x1574u))
            return 0;
        const unsigned push_cycles = registers->xf ? 3u : 4u;
        Lufia2SpanFetch(registers, pc, 1u, false);
        if (!registers->xf)
            registers->write(registers->mem, registers->sp--, (uint8_t)(registers->x >> 8));
        registers->write(registers->mem, registers->sp--, (uint8_t)registers->x);
        Lufia2SpanAccountInstruction(cpu, push_cycles);
        if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
            progress = 1;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

        Lufia2SpanFetch(registers, pc + 1u, 1u, true);
        registers->write(registers->mem, registers->sp--, interp816_getFlags(registers));
        Lufia2SpanAccountInstruction(cpu, 3u);
        if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
            progress = 2;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

        Lufia2SpanFetch(registers, pc + 2u, 2u, true);
        registers->mf = registers->xf = false;
        Lufia2SpanAccountInstruction(cpu, 3u);

        for (unsigned index = 0; index < 2u; ++index) {
            Lufia2SpanFetch(registers, pc + 4u + index * 3u, 3u, true);
            const uint32_t product = bank + 0x1574u + index * 2u;
            Lufia2DecompWriteData(registers, product, product + 1u, 0u, true);
            Lufia2SpanAccountInstruction(cpu, 5u);
            if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
                progress = 4 + index;
            Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
        }

        Lufia2SpanFetch(registers, pc + 10u, 3u, true);
        Lufia2DecompApplyOperand(registers, 0xa2u, 16u, false);
        registers->pc = 0x800du;
        registers->cyclesUsed = 3u;
        Lufia2SpanAccountInstruction(cpu, 3u);
        *tail_steps = progress ? 6 - progress : -5;
        return 19u + push_cycles;
    }

    Lufia2SpanFetch(registers, pc, 1u, false);
    interp816_setFlags(registers, registers->read(registers->mem, ++registers->sp));
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = 1;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    const unsigned pull_cycles = registers->xf ? 4u : 5u;
    Lufia2SpanFetch(registers, pc + 1u, 1u, true);
    uint16_t index = registers->read(registers->mem, ++registers->sp);
    if (!registers->xf)
        index |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
    Lufia2DecompApplyOperand(registers, 0xa2u, index, registers->xf);
    Lufia2SpanAccountInstruction(cpu, pull_cycles);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = 2;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 2u, 1u, true);
    uint16_t low = registers->read(registers->mem, ++registers->sp);
    low |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
    registers->k = registers->read(registers->mem, ++registers->sp);
    registers->pc = (uint16_t)(low + 1u);
    registers->cyclesUsed = 6u;
    Lufia2SpanAccountInstruction(cpu, 6u);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = 3;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    *tail_steps = progress ? 3 - progress : -2;
    return 10u + pull_cycles;
}

int Lufia2DecompRunMenuMultiply(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, long room, long *tail_steps) {
    if (pc == 0x82800du)
        return room >= 10
            ? RunMenuMultiplyStep(registers, cpu, pc, opcode, dynamic_epoch, write_epoch, tail_steps)
            : 0;

    return room >= (pc == 0x828000u ? 6 : 3)
        ? RunMenuMultiplyFrame(registers, cpu, pc, opcode, dynamic_epoch, write_epoch, tail_steps)
        : 0;
}

int Lufia2DecompRunMenuSlotClear(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count) {
    if (pc < 0x829214u || pc > 0x829245u)
        return 0;
    const uint32_t base = pc < 0x82922du ? 0x829214u : 0x82922du;
    const unsigned phase = pc - base;
    switch (phase) {
    case 0u: case 1u: case 24u: break;
    case 3u: case 4u: case 7u: case 8u: case 10u:
    case 17u: case 18u: case 21u: case 23u:
        if (registers->mf || registers->xf) return 0;
        break;
    case 12u: case 15u:
        if (!registers->mf || registers->xf) return 0;
        break;
    default: return 0;
    }
    if (registers->e || !step_budget ||
        (registers->xf && (registers->x > 0xffu || registers->y > 0xffu)) ||
        registers->waiting || registers->stopped || registers->nmiWanted || registers->irqWanted ||
        !Lufia2DecompFrameRangeQuiet(base, base + 25u))
        return 0;
    const uint16_t table = base == 0x829214u ? 0x11d8u : 0x11e8u;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 1u, &offset);
    if (!cart || offset < phase) return 0;
    const unsigned first = offset - phase;
    if (cart->romSize < first + 25u ||
        Lufia2CodeDiffers(cart, first, "\x08\xc2\x30\x8a\xa2\x00\x00\x4a\x90\x07\xe2\x20\x9e", 13u) ||
        Lufia2CodeByteDiffers(cart, first + 13u, (uint8_t)table) ||
        Lufia2CodeDiffers(cart, first + 14u, "\x11\xc2\x20\xe8\xe0\x10\x00\xd0\xf0\x28\x6b", 11u))
        return 0;
    const uint32_t bank = (uint32_t)registers->db << 16;
    NativeSpanState span = BeginNativeSpan(cpu, step_budget);
    switch (phase) {
    case 0u: goto save_status;
    case 1u: goto widen;
    case 3u: goto load_mask;
    case 4u: goto clear_index;
    case 7u: goto shift_mask;
    case 8u: goto branch_bit;
    case 10u: goto narrow;
    case 12u: goto clear_slot;
    case 15u: goto widen_accumulator;
    case 17u: goto advance_slot;
    case 18u: goto compare_end;
    case 21u: goto repeat_scan;
    case 23u: goto restore_status;
    case 24u: goto return_long;
    default: return 0;
    }
save_status:
    if (!NativeSpanClockAllows(&span, cpu, 3u) || registers->sp < 0x1f01u || registers->sp > 0x1fffu)
        goto finished;
    Lufia2SpanFetch(registers, base, 1u, span.instructions != 0u);
    registers->write(registers->mem, registers->sp--, interp816_getFlags(registers));
    NativeSpanStep(&span, registers, cpu, 3u, (uint16_t)(base + 1u));
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
widen:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, base + 1u, 2u, span.instructions != 0u);
    registers->mf = false;
    registers->xf = false;
    NativeSpanStep(&span, registers, cpu, 3u, (uint16_t)(base + 3u));
load_mask:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, base + 3u, 1u, span.instructions != 0u);
    Lufia2DecompRunTransferOrFlags(registers, 0x8au);
    NativeSpanStep(&span, registers, cpu, 2u, (uint16_t)(base + 4u));
clear_index:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, base + 4u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, 0u, false);
    NativeSpanStep(&span, registers, cpu, 3u, (uint16_t)(base + 7u));
shift_mask:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, base + 7u, 1u, span.instructions != 0u);
    {
        const uint16_t value = registers->a;
        registers->c = (value & 1u) != 0u;
        Lufia2DecompApplyOperand(registers, 0xa9u, value >> 1, false);
    }
    NativeSpanStep(&span, registers, cpu, 2u, (uint16_t)(base + 8u));
branch_bit:
    {
        const bool clear = registers->c;
        const unsigned cycles = clear ? 2u : 3u;
        if (!NativeSpanClockAllows(&span, cpu, cycles)) goto finished;
        Lufia2SpanFetch(registers, base + 8u, 2u, span.instructions != 0u);
        NativeSpanStep(&span, registers, cpu, cycles, (uint16_t)(base + (clear ? 10u : 17u)));
        if (!clear) goto advance_slot;
    }
narrow:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, base + 10u, 2u, span.instructions != 0u);
    registers->mf = true;
    NativeSpanStep(&span, registers, cpu, 3u, (uint16_t)(base + 12u));
clear_slot:
    {
        const uint32_t address = (bank + table + registers->x) & 0xffffffu;
        if (!NativeSpanClockAllows(&span, cpu, 6u) || !Lufia2DecompIsWramByte(address))
            goto finished;
        Lufia2SpanFetch(registers, base + 12u, 3u, span.instructions != 0u);
        registers->write(registers->mem, address, 0u);
        NativeSpanStep(&span, registers, cpu, 6u, (uint16_t)(base + 15u));
        NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    }
widen_accumulator:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, base + 15u, 2u, span.instructions != 0u);
    registers->mf = false;
    NativeSpanStep(&span, registers, cpu, 3u, (uint16_t)(base + 17u));
advance_slot:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, base + 17u, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, (uint16_t)(registers->x + 1u), false);
    NativeSpanStep(&span, registers, cpu, 2u, (uint16_t)(base + 18u));
compare_end:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, base + 18u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xe0u, 0x0010u, false);
    NativeSpanStep(&span, registers, cpu, 3u, (uint16_t)(base + 21u));
repeat_scan:
    {
        const bool repeat = !registers->z;
        const unsigned cycles = repeat ? 3u : 2u;
        if (!NativeSpanClockAllows(&span, cpu, cycles)) goto finished;
        Lufia2SpanFetch(registers, base + 21u, 2u, span.instructions != 0u);
        NativeSpanStep(&span, registers, cpu, cycles, (uint16_t)(base + (repeat ? 7u : 23u)));
        if (repeat) {
            if (++span.slots < 8u) goto shift_mask;
            goto finished;
        }
    }
restore_status:
    if (!NativeSpanClockAllows(&span, cpu, 4u) || registers->sp < 0x1f00u || registers->sp > 0x1ffeu)
        goto finished;
    Lufia2SpanFetch(registers, base + 23u, 1u, span.instructions != 0u);
    interp816_setFlags(registers, registers->read(registers->mem, ++registers->sp));
    NativeSpanStep(&span, registers, cpu, 4u, (uint16_t)(base + 24u));
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
return_long:
    if (!NativeSpanClockAllows(&span, cpu, 6u) || registers->sp < 0x1f00u || registers->sp > 0x1ffcu)
        goto finished;
    Lufia2SpanFetch(registers, base + 24u, 1u, span.instructions != 0u);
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

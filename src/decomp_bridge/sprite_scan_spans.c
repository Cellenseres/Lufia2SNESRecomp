#include "rom_code_guard.h"
#include "sprite_loading_spans.h"

#include "native_span_support.h"

int Lufia2DecompRunFieldSpriteScan(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count) {
    if (registers->e || !registers->mf || !registers->xf || registers->x > 0xffu ||
        registers->y > 0xffu || registers->waiting || registers->stopped ||
        registers->nmiWanted || registers->irqWanted || !step_budget ||
        !Lufia2DecompFrameRangeQuiet(0x83a29bu, 0x83a2a2u) ||
        !Lufia2DecompFrameRangeQuiet(0x83a319u, 0x83a321u))
        return 0;
    const bool header = pc == 0x83a29bu || pc == 0x83a29eu || pc == 0x83a2a0u;
    const bool tail = pc == 0x83a319u || pc == 0x83a31au || pc == 0x83a31cu || pc == 0x83a31eu;
    if (!header && !tail) return 0;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 1u, &offset);
    const unsigned delta = (pc & 0xffffu) - 0xa29bu;
    if (!cart || offset < delta) return 0;
    const unsigned first = offset - delta;
    if (cart->romSize < first + 0x86u ||
        Lufia2CodeDiffers(cart, first, "\xbd\x22\x06\x89\x04\xd0\x77", 7u) ||
        Lufia2CodeDiffers(cart, first + 0x7eu, "\xe8\xe0\x48\xf0\x03\x82\x7a\xff", 8u))
        return 0;
    const uint32_t bank = (uint32_t)registers->db << 16;
    if (!Lufia2DecompIsWramByte(bank + 0x0622u) ||
        !Lufia2DecompIsWramByte(bank + 0x0721u))
        return 0;
    NativeSpanState span = BeginNativeSpan(cpu, step_budget);
    switch (pc) {
    case 0x83a29bu: goto load_status;
    case 0x83a29eu: goto test_status;
    case 0x83a2a0u: goto branch_status;
    case 0x83a319u: goto advance_slot;
    case 0x83a31au: goto compare_slot;
    case 0x83a31cu: goto branch_end;
    case 0x83a31eu: goto repeat_scan;
    default: return 0;
    }
load_status:
    {
        const unsigned cycles = 4u + (registers->x >= 0xdeu);
        if (!NativeSpanClockAllows(&span, cpu, cycles)) goto finished;
        Lufia2SpanFetch(registers, 0x83a29bu, 3u, span.instructions != 0u);
        const uint8_t status = registers->read(registers->mem, bank + 0x0622u + registers->x);
        Lufia2DecompApplyOperand(registers, 0xa9u, status, true);
        NativeSpanStep(&span, registers, cpu, cycles, 0xa29eu);
        NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    }
test_status:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x83a29eu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x89u, 4u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xa2a0u);
branch_status:
    {
        const bool skip = !registers->z;
        const unsigned cycles = skip ? 3u : 2u;
        if (!NativeSpanClockAllows(&span, cpu, cycles)) goto finished;
        Lufia2SpanFetch(registers, 0x83a2a0u, 2u, span.instructions != 0u);
        NativeSpanStep(&span, registers, cpu, cycles, skip ? 0xa319u : 0xa2a2u);
        if (!skip) goto finished;
    }
advance_slot:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x83a319u, 1u, span.instructions != 0u);
    registers->x = (uint8_t)(registers->x + 1u);
    registers->n = (registers->x & 0x80u) != 0u;
    registers->z = registers->x == 0u;
    NativeSpanStep(&span, registers, cpu, 2u, 0xa31au);
compare_slot:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x83a31au, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xe0u, 0x48u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xa31cu);
branch_end:
    {
        const bool end = registers->z;
        const unsigned cycles = end ? 3u : 2u;
        if (!NativeSpanClockAllows(&span, cpu, cycles)) goto finished;
        Lufia2SpanFetch(registers, 0x83a31cu, 2u, span.instructions != 0u);
        NativeSpanStep(&span, registers, cpu, cycles, end ? 0xa321u : 0xa31eu);
        if (end) goto finished;
    }
repeat_scan:
    if (!NativeSpanClockAllows(&span, cpu, 4u)) goto finished;
    Lufia2SpanFetch(registers, 0x83a31eu, 3u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, 4u, 0xa29bu);
    if (++span.slots < 8u) goto load_status;
finished:
    return CompleteNativeSpan(&span, step_count);
}

int Lufia2DecompRunSpriteUploadScan(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count) {
    if (registers->e || !registers->mf || registers->xf ||
        registers->waiting || registers->stopped || registers->nmiWanted ||
        registers->irqWanted || !step_budget ||
        !Lufia2DecompFrameRangeQuiet(0x84819au, 0x84819fu) ||
        !Lufia2DecompFrameRangeQuiet(0x8481f6u, 0x8481fdu))
        return 0;
    if (pc != 0x84819au && pc != 0x84819du && pc != 0x8481f6u &&
        pc != 0x8481f7u && pc != 0x8481f8u && pc != 0x8481fbu)
        return 0;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 1u, &offset);
    const unsigned delta = (pc & 0xffffu) - 0x819au;
    if (!cart || offset < delta) return 0;
    const unsigned first = offset - delta;
    if (cart->romSize < first + 0x63u ||
        Lufia2CodeDiffers(cart, first, "\xbc\xc2\x05\xf0\x57", 5u) ||
        Lufia2CodeDiffers(cart, first + 0x5cu, "\xe8\xe8\xe0\x10\x00\xd0\x9d", 7u))
        return 0;
    const uint32_t bank = (uint32_t)registers->db << 16;
    NativeSpanState span = BeginNativeSpan(cpu, step_budget);
    switch (pc) {
    case 0x84819au: goto load_source;
    case 0x84819du: goto branch_source;
    case 0x8481f6u: goto advance_low;
    case 0x8481f7u: goto advance_high;
    case 0x8481f8u: goto compare_slot;
    case 0x8481fbu: goto repeat_scan;
    default: return 0;
    }
load_source:
    {
        const uint32_t low = (bank + 0x05c2u + registers->x) & 0xffffffu;
        const uint32_t high = (low + 1u) & 0xffffffu;
        const unsigned cycles = 5u + (registers->x >= 0x3eu);
        if (!NativeSpanClockAllows(&span, cpu, cycles) ||
            !Lufia2DecompIsWramByte(low) || !Lufia2DecompIsWramByte(high))
            goto finished;
        Lufia2SpanFetch(registers, 0x84819au, 3u, span.instructions != 0u);
        const uint16_t source = Lufia2DecompReadData(registers, low, high, true);
        Lufia2DecompApplyOperand(registers, 0xa0u, source, false);
        NativeSpanStep(&span, registers, cpu, cycles, 0x819du);
        NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    }
branch_source:
    {
        const bool empty = registers->z;
        const unsigned cycles = empty ? 3u : 2u;
        if (!NativeSpanClockAllows(&span, cpu, cycles)) goto finished;
        Lufia2SpanFetch(registers, 0x84819du, 2u, span.instructions != 0u);
        NativeSpanStep(&span, registers, cpu, cycles, empty ? 0x81f6u : 0x819fu);
        if (!empty) goto finished;
    }
advance_low:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x8481f6u, 1u, span.instructions != 0u);
    registers->x = (uint16_t)(registers->x + 1u);
    registers->n = (registers->x & 0x8000u) != 0u;
    registers->z = registers->x == 0u;
    NativeSpanStep(&span, registers, cpu, 2u, 0x81f7u);
advance_high:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x8481f7u, 1u, span.instructions != 0u);
    registers->x = (uint16_t)(registers->x + 1u);
    registers->n = (registers->x & 0x8000u) != 0u;
    registers->z = registers->x == 0u;
    NativeSpanStep(&span, registers, cpu, 2u, 0x81f8u);
compare_slot:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, 0x8481f8u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xe0u, 0x10u, false);
    NativeSpanStep(&span, registers, cpu, 3u, 0x81fbu);
repeat_scan:
    {
        const bool repeat = !registers->z;
        const unsigned cycles = repeat ? 3u : 2u;
        if (!NativeSpanClockAllows(&span, cpu, cycles)) goto finished;
        Lufia2SpanFetch(registers, 0x8481fbu, 2u, span.instructions != 0u);
        NativeSpanStep(&span, registers, cpu, cycles, repeat ? 0x819au : 0x81fdu);
        if (repeat && ++span.slots < 8u) goto load_source;
    }
finished:
    return CompleteNativeSpan(&span, step_count);
}

int Lufia2DecompRunFieldPendingScan(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count) {
    switch (pc) {
    case 0x80ee7bu: case 0x80ee7cu: case 0x80ee80u: case 0x80ee82u:
    case 0x80eedeu: case 0x80eedfu: case 0x80eee0u: case 0x80eee3u:
        break;
    default: return 0;
    }
    if (registers->e || !registers->mf || registers->xf || !step_budget ||
        registers->waiting || registers->stopped || registers->nmiWanted || registers->irqWanted ||
        !Lufia2DecompFrameRangeQuiet(0x80ee7bu, 0x80ee84u) ||
        !Lufia2DecompFrameRangeQuiet(0x80eedeu, 0x80eee5u))
        return 0;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 1u, &offset);
    const unsigned delta = (pc & 0xffffu) - 0xee7bu;
    if (!cart || offset < delta) return 0;
    const unsigned first = offset - delta;
    if (cart->romSize < first + 0x6au ||
        Lufia2CodeDiffers(cart, first, "\xda\xbf\x9c\xd6\x7f\xc9\xff\xf0\x5a", 9u) ||
        Lufia2CodeDiffers(cart, first + 0x63u, "\xfa\xe8\xe0\x30\x00\xd0\x96", 7u))
        return 0;
    NativeSpanState span = BeginNativeSpan(cpu, step_budget);
    switch (pc) {
    case 0x80ee7bu: goto save_index;
    case 0x80ee7cu: goto load_record;
    case 0x80ee80u: goto compare_empty;
    case 0x80ee82u: goto branch_empty;
    case 0x80eedeu: goto restore_index;
    case 0x80eedfu: goto advance_index;
    case 0x80eee0u: goto compare_end;
    case 0x80eee3u: goto repeat_scan;
    default: return 0;
    }
save_index:
    if (!NativeSpanClockAllows(&span, cpu, 4u) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    Lufia2SpanFetch(registers, 0x80ee7bu, 1u, span.instructions != 0u);
    registers->write(registers->mem, registers->sp--, (uint8_t)(registers->x >> 8));
    registers->write(registers->mem, registers->sp--, (uint8_t)registers->x);
    NativeSpanStep(&span, registers, cpu, 4u, 0xee7cu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
load_record:
    {
        const uint32_t address = 0x7fd69cu + registers->x;
        if (!NativeSpanClockAllows(&span, cpu, 5u) || !Lufia2DecompIsWramByte(address))
            goto finished;
        Lufia2SpanFetch(registers, 0x80ee7cu, 4u, span.instructions != 0u);
        Lufia2DecompApplyOperand(registers, 0xa9u, registers->read(registers->mem, address), true);
        NativeSpanStep(&span, registers, cpu, 5u, 0xee80u);
        NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    }
compare_empty:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x80ee80u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xc9u, 0xffu, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xee82u);
branch_empty:
    {
        const bool empty = registers->z;
        const unsigned cycles = empty ? 3u : 2u;
        if (!NativeSpanClockAllows(&span, cpu, cycles)) goto finished;
        Lufia2SpanFetch(registers, 0x80ee82u, 2u, span.instructions != 0u);
        NativeSpanStep(&span, registers, cpu, cycles, empty ? 0xeedeu : 0xee84u);
        if (!empty) goto finished;
    }
restore_index:
    if (!NativeSpanClockAllows(&span, cpu, 5u) || registers->sp < 0x1f00u || registers->sp > 0x1ffdu)
        goto finished;
    Lufia2SpanFetch(registers, 0x80eedeu, 1u, span.instructions != 0u);
    {
        uint16_t value = registers->read(registers->mem, ++registers->sp);
        value |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
        Lufia2DecompApplyOperand(registers, 0xa2u, value, false);
        NativeSpanStep(&span, registers, cpu, 5u, 0xeedfu);
        NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    }
advance_index:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x80eedfu, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, (uint16_t)(registers->x + 1u), false);
    NativeSpanStep(&span, registers, cpu, 2u, 0xeee0u);
compare_end:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, 0x80eee0u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xe0u, 0x0030u, false);
    NativeSpanStep(&span, registers, cpu, 3u, 0xeee3u);
repeat_scan:
    {
        const bool repeat = !registers->z;
        const unsigned cycles = repeat ? 3u : 2u;
        if (!NativeSpanClockAllows(&span, cpu, cycles)) goto finished;
        Lufia2SpanFetch(registers, 0x80eee3u, 2u, span.instructions != 0u);
        NativeSpanStep(&span, registers, cpu, cycles, repeat ? 0xee7bu : 0xeee5u);
        if (repeat && ++span.slots < 8u) goto save_index;
    }
finished:
    return CompleteNativeSpan(&span, step_count);
}

int Lufia2DecompRunFieldVisibleActorScan(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count) {
    switch (pc) {
    case 0x80ef34u: case 0x80ef37u: case 0x80ef39u: case 0x80ef8au: case 0x80ef8bu:
        break;
    default: return 0;
    }
    if (registers->e || !registers->mf || registers->xf || !step_budget ||
        registers->waiting || registers->stopped || registers->nmiWanted || registers->irqWanted ||
        !Lufia2DecompFrameRangeQuiet(0x80ef34u, 0x80ef3bu) ||
        !Lufia2DecompFrameRangeQuiet(0x80ef8au, 0x80ef8du))
        return 0;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 1u, &offset);
    const unsigned delta = (pc & 0xffffu) - 0xef34u;
    if (!cart || offset < delta) return 0;
    const unsigned first = offset - delta;
    if (cart->romSize < first + 0x59u ||
        Lufia2CodeDiffers(cart, first, "\xb9\x22\x06\x89\x06\xd0\x4f", 7u) ||
        Lufia2CodeDiffers(cart, first + 0x56u, "\x88\x10\xa7", 3u))
        return 0;
    const uint32_t bank = (uint32_t)registers->db << 16;
    NativeSpanState span = BeginNativeSpan(cpu, step_budget);
    switch (pc) {
    case 0x80ef34u: goto load_status;
    case 0x80ef37u: goto test_status;
    case 0x80ef39u: goto branch_status;
    case 0x80ef8au: goto previous_actor;
    case 0x80ef8bu: goto repeat_scan;
    default: return 0;
    }
load_status:
    {
        const uint32_t address = (bank + 0x0622u + registers->y) & 0xffffffu;
        const unsigned cycles = 4u + (registers->y >= 0xdeu);
        if (!NativeSpanClockAllows(&span, cpu, cycles) || !Lufia2DecompIsWramByte(address))
            goto finished;
        Lufia2SpanFetch(registers, 0x80ef34u, 3u, span.instructions != 0u);
        Lufia2DecompApplyOperand(registers, 0xa9u, registers->read(registers->mem, address), true);
        NativeSpanStep(&span, registers, cpu, cycles, 0xef37u);
        NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    }
test_status:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x80ef37u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x89u, 0x06u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xef39u);
branch_status:
    {
        const bool skip = !registers->z;
        const unsigned cycles = skip ? 3u : 2u;
        if (!NativeSpanClockAllows(&span, cpu, cycles)) goto finished;
        Lufia2SpanFetch(registers, 0x80ef39u, 2u, span.instructions != 0u);
        NativeSpanStep(&span, registers, cpu, cycles, skip ? 0xef8au : 0xef3bu);
        if (!skip) goto finished;
    }
previous_actor:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x80ef8au, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa0u, (uint16_t)(registers->y - 1u), false);
    NativeSpanStep(&span, registers, cpu, 2u, 0xef8bu);
repeat_scan:
    {
        const bool repeat = !registers->n;
        const unsigned cycles = repeat ? 3u : 2u;
        if (!NativeSpanClockAllows(&span, cpu, cycles)) goto finished;
        Lufia2SpanFetch(registers, 0x80ef8bu, 2u, span.instructions != 0u);
        NativeSpanStep(&span, registers, cpu, cycles, repeat ? 0xef34u : 0xef8du);
        if (repeat && ++span.slots < 8u) goto load_status;
    }
finished:
    return CompleteNativeSpan(&span, step_count);
}

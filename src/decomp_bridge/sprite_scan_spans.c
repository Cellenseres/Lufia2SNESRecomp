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
        memcmp(cart->rom + first, "\xbd\x22\x06\x89\x04\xd0\x77", 7u) ||
        memcmp(cart->rom + first + 0x7eu, "\xe8\xe0\x48\xf0\x03\x82\x7a\xff", 8u))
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
        memcmp(cart->rom + first, "\xbc\xc2\x05\xf0\x57", 5u) ||
        memcmp(cart->rom + first + 0x5cu, "\xe8\xe8\xe0\x10\x00\xd0\x9d", 7u))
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

#include "field_memory_spans.h"

#include "native_span_support.h"
#include "rom_code_guard.h"

bool Lufia2DecompIsDecompressSourceByte(const Cart *cart, uint32_t address) {
    if (Lufia2DecompIsWramByte(address)) return true;
    const unsigned offset = ((address >> 16) & 0x7fu) * 0x8000u + (address & 0x7fffu);
    return (address & 0x8000u) != 0u && offset < cart->romSize;
}


#if defined(_MSC_VER)
__declspec(noinline)
#elif defined(__GNUC__)
__attribute__((noinline))
#endif
static int Lufia2DecompRunDecompressTail(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count) {
    const bool symbol = pc == 0x808efau || pc == 0x808efcu;
    if ((!symbol && pc != 0x808f40u && pc != 0x808f42u) || !cpu || !cpu->ram ||
        registers->e || (registers->xf && (registers->x > 0xffu || registers->y > 0xffu)) ||
        !step_budget || registers->waiting || registers->stopped ||
        registers->nmiWanted || registers->irqWanted)
        return 0;
    const uint32_t first_pc = symbol ? 0x808efau : 0x808f40u;
    // Entry hooks are handled by the dispatcher; guard the combined continuation.
    if (!Lufia2DecompFrameRangeQuiet(pc + 1u, first_pc + 4u)) return 0;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 1u, &offset);
    const unsigned delta = pc - first_pc;
    if (!cart || offset < delta) return 0;
    const unsigned first = offset - delta;
    if (cart->romSize < first + 4u || Lufia2CodeDiffers(cart, first,
        symbol ? "\xb7\x5d\x30\x42" : "\x06\x65\x90\xcc", 4u))
        return 0;
    const bool wide = !registers->mf;
    const unsigned direct_penalty = (registers->dp & 0xffu) != 0u;
    NativeSpanState span = {BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline), step_budget, 0, 0, 0, 0};
    if (pc != first_pc) goto branch;
    if (symbol) {
        const uint16_t low = (uint16_t)(registers->dp + 0x5du);
        const uint16_t high = (uint16_t)(registers->dp + 0x5eu);
        const uint16_t bank = (uint16_t)(registers->dp + 0x5fu);
        const unsigned cycles = 6u + wide + direct_penalty;
        if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) || !Lufia2DecompIsWramByte(low) ||
            !Lufia2DecompIsWramByte(high) || !Lufia2DecompIsWramByte(bank)) goto finished;
        const uint32_t pointer = cpu->ram[low] | ((uint32_t)cpu->ram[high] << 8) |
            ((uint32_t)cpu->ram[bank] << 16);
        const uint32_t address = (pointer + registers->y) & 0xffffffu;
        const uint32_t next = (address + 1u) & 0xffffffu;
        if (!Lufia2DecompIsDecompressSourceByte(cart, address) ||
            (wide && !Lufia2DecompIsDecompressSourceByte(cart, next)))
            goto finished;
        Lufia2SpanFetch(registers, first_pc, 2u, false);
        uint32_t source = Lufia2DecompReadData(registers, low, high, true);
        source |= (uint32_t)registers->read(registers->mem, bank) << 16;
        source = (source + registers->y) & 0xffffffu;
        Lufia2DecompApplyOperand(registers, 0xa9u,
            Lufia2DecompReadData(registers, source, (source + 1u) & 0xffffffu, wide), !wide);
        NativeSpanStep(&span, registers, cpu, cycles, 0x8efcu);
        NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    } else {
        const uint16_t low = (uint16_t)(registers->dp + 0x65u);
        const uint16_t high = (uint16_t)(registers->dp + 0x66u);
        const unsigned cycles = 5u + 2u * wide + direct_penalty;
        if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) || !Lufia2DecompIsWramByte(low) ||
            (wide && !Lufia2DecompIsWramByte(high))) goto finished;
        Lufia2SpanFetch(registers, first_pc, 2u, false);
        Lufia2DecompModifyWram(registers, 0x06u, low, high, wide);
        NativeSpanStep(&span, registers, cpu, cycles, 0x8f42u);
        NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    }
branch:
    {
        const bool taken = symbol ? registers->n : !registers->c;
        const unsigned cycles = taken ? 3u : 2u;
        if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline)) goto finished;
        Lufia2SpanFetch(registers, first_pc + 2u, 2u, span.instructions != 0u);
        const uint16_t next = symbol ? (taken ? 0x8f40u : 0x8efeu) : (taken ? 0x8f10u : 0x8f44u);
        NativeSpanStep(&span, registers, cpu, cycles, next);
    }
finished:
    if (!span.instructions) return 0;
    *step_count = span.progress ? span.instructions - span.progress : *step_count + span.instructions - 1;
    return (int)span.cycles;
}
#if defined(_MSC_VER)
__declspec(noinline)
#elif defined(__GNUC__)
__attribute__((noinline))
#endif
static int Lufia2DecompRunDecompressLiteral(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                            uint64_t dynamic_epoch, uint64_t write_epoch,
                                            unsigned step_budget, long *step_count) {
    uint32_t first_pc, end_pc;
    if (pc >= 0x808ef4u && pc < 0x808efau) {
        first_pc = 0x808ef4u;
        end_pc = 0x808efau;
    } else if (pc >= 0x808efeu && pc < 0x808f10u) {
        first_pc = 0x808efeu;
        end_pc = 0x808f10u;
    } else if (pc >= 0x808f10u && pc < 0x808f14u) {
        first_pc = 0x808f10u;
        end_pc = 0x808f14u;
    } else if (pc >= 0x808f14u && pc < 0x808f21u) {
        first_pc = 0x808f14u;
        end_pc = 0x808f21u;
    } else if (pc >= 0x808f21u && pc < 0x808f24u) {
        first_pc = 0x808f21u;
        end_pc = 0x808f24u;
    } else if (pc >= 0x808f24u && pc < 0x808f2bu) {
        first_pc = 0x808f24u;
        end_pc = 0x808f2bu;
    } else if (pc >= 0x808f2bu && pc < 0x808f32u) {
        first_pc = 0x808f2bu;
        end_pc = 0x808f32u;
    } else
        return 0;
    const bool restoring = first_pc == 0x808f21u;
    if (!cpu || !cpu->ram || registers->e || !step_budget ||
        (!restoring && (!registers->mf || registers->xf)) ||
        (registers->xf && (registers->x > 0xffu || registers->y > 0xffu)) || registers->waiting ||
        registers->stopped || registers->nmiWanted || registers->irqWanted ||
        (pc + 1u < end_pc && !Lufia2DecompFrameRangeQuiet(pc + 1u, end_pc)))
        return 0;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 1u, &offset);
    const unsigned delta = pc - first_pc;
    if (!cart || offset < delta)
        return 0;
    const unsigned first = offset - delta;
    if (cart->romSize < first + end_pc - first_pc)
        return 0;
    switch (first_pc) {
    case 0x808ef4u:
        if (Lufia2CodeDiffers(cart, first, "\x85\x65\xa9\x08\x85\x66", 6u))
            return 0;
        break;
    case 0x808efeu:
        if (Lufia2CodeDiffers(cart, first,
                   "\x9d\x00\x00\xe8\xe4\x63\xf0\x1b\xc8\xd0\xf1\xa0\x00\x80\xe6\x5f\x80\xea", 18u))
            return 0;
        break;
    case 0x808f10u:
        if (Lufia2CodeDiffers(cart, first, "\x9d\x00\x00\xe8", 4u))
            return 0;
        break;
    case 0x808f14u:
        if (Lufia2CodeDiffers(cart, first, "\xe4\x63\xf0\x09\xc8\xf0\x10\xc6\x66\xd0\xdb\x80\xce", 13u))
            return 0;
        break;
    case 0x808f21u:
        if (Lufia2CodeDiffers(cart, first, "\xab\x28\x6b", 3u))
            return 0;
        break;
    case 0x808f24u:
        if (Lufia2CodeDiffers(cart, first, "\xa0\x00\x80\xe6\x5f\x80\xc9", 7u))
            return 0;
        break;
    case 0x808f2bu:
        if (Lufia2CodeDiffers(cart, first, "\xa0\x00\x80\xe6\x5f\x80\xe9", 7u))
            return 0;
        break;
    default: return 0;
    }
    const unsigned direct_penalty = (registers->dp & 0xffu) != 0u;
    NativeSpanState span = {BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline), step_budget, 0, 0, 0, 0};
    switch (pc) {
    case 0x808ef4u: goto store_flags;
    case 0x808ef6u: goto load_flag_count;
    case 0x808ef8u: goto store_flag_count;
    case 0x808efeu: goto store_symbol;
    case 0x808f01u: goto advance_symbol_destination;
    case 0x808f02u: goto compare_symbol_end;
    case 0x808f04u: goto finish_symbol;
    case 0x808f06u: goto advance_symbol_source;
    case 0x808f07u: goto repeat_symbol;
    case 0x808f09u: goto reset_symbol_source;
    case 0x808f0cu: goto advance_symbol_bank;
    case 0x808f0eu: goto resume_symbol;
    case 0x808f10u: goto store_flag_literal;
    case 0x808f13u: goto advance_flag_destination;
    case 0x808f14u: goto compare_flag_end;
    case 0x808f16u: goto finish_flag;
    case 0x808f18u: goto advance_flag_source;
    case 0x808f19u: goto wrap_flag_source;
    case 0x808f1bu: goto count_flags;
    case 0x808f1du: goto repeat_flag;
    case 0x808f1fu: goto resume_control;
    case 0x808f21u: goto restore_bank;
    case 0x808f22u: goto restore_status;
    case 0x808f23u: goto return_long;
    case 0x808f24u: goto reset_control_source;
    case 0x808f27u: goto advance_control_bank;
    case 0x808f29u: goto resume_control_suffix;
    case 0x808f2bu: goto reset_flag_source;
    case 0x808f2eu: goto advance_flag_bank;
    case 0x808f30u: goto resume_flag_counter;
    default: return 0;
    }
store_flags: {
    const uint16_t low = (uint16_t)(registers->dp + 0x65u);
    const uint16_t high = (uint16_t)(low + 1u);
    if (!NativeSpanStepAllowed(&span, cpu, 3u + direct_penalty, *lufia2_native_span_timing.deadline) || !Lufia2DecompIsWramByte(low))
        goto finished;
    Lufia2SpanFetch(registers, 0x808ef4u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, low, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, 3u + direct_penalty, 0x8ef6u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
load_flag_count:
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x808ef6u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0008u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8ef8u);
store_flag_count: {
    const uint16_t low = (uint16_t)(registers->dp + 0x66u);
    const uint16_t high = (uint16_t)(low + 1u);
    if (!NativeSpanStepAllowed(&span, cpu, 3u + direct_penalty, *lufia2_native_span_timing.deadline) || !Lufia2DecompIsWramByte(low))
        goto finished;
    Lufia2SpanFetch(registers, 0x808ef8u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, low, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, 3u + direct_penalty, 0x8efau);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
    goto finished;
store_symbol: {
    const uint32_t address = (((uint32_t)registers->db << 16) + registers->x) & 0xffffffu;
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *lufia2_native_span_timing.deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x808efeu, 3u, span.instructions != 0u);
    registers->write(registers->mem, address, (uint8_t)registers->a);
    NativeSpanStep(&span, registers, cpu, 6u, 0x8f01u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
advance_symbol_destination:
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f01u, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, (uint16_t)(registers->x + 1u), false);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8f02u);
compare_symbol_end: {
    const uint16_t low = (uint16_t)(registers->dp + 0x63u);
    const uint16_t high = (uint16_t)(low + 1u);
    if (!NativeSpanStepAllowed(&span, cpu, 4u + direct_penalty, *lufia2_native_span_timing.deadline) || !Lufia2DecompIsWramByte(low) ||
        !Lufia2DecompIsWramByte(high))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f02u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xe0u, Lufia2DecompReadData(registers, low, high, true), false);
    NativeSpanStep(&span, registers, cpu, 4u + direct_penalty, 0x8f04u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
finish_symbol: {
    const bool taken = registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f04u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x8f21u : 0x8f06u);
    if (taken)
        goto finished;
}
advance_symbol_source:
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f06u, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa0u, (uint16_t)(registers->y + 1u), false);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8f07u);
repeat_symbol: {
    const bool taken = !registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f07u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x8efau : 0x8f09u);
    if (taken)
        goto finished;
}
reset_symbol_source:
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f09u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa0u, 0x8000u, false);
    NativeSpanStep(&span, registers, cpu, 3u, 0x8f0cu);
advance_symbol_bank: {
    const uint16_t low = (uint16_t)(registers->dp + 0x5fu);
    const uint16_t high = (uint16_t)(low + 1u);
    if (!NativeSpanStepAllowed(&span, cpu, 5u + direct_penalty, *lufia2_native_span_timing.deadline) || !Lufia2DecompIsWramByte(low))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f0cu, 2u, span.instructions != 0u);
    Lufia2DecompModifyWram(registers, 0xe6u, low, high, false);
    NativeSpanStep(&span, registers, cpu, 5u + direct_penalty, 0x8f0eu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
resume_symbol:
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f0eu, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, 3u, 0x8efau);
    goto finished;
store_flag_literal: {
    const uint32_t address = (((uint32_t)registers->db << 16) + registers->x) & 0xffffffu;
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *lufia2_native_span_timing.deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f10u, 3u, span.instructions != 0u);
    registers->write(registers->mem, address, (uint8_t)registers->a);
    NativeSpanStep(&span, registers, cpu, 6u, 0x8f13u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
advance_flag_destination:
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f13u, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, (uint16_t)(registers->x + 1u), false);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8f14u);
    goto finished;
compare_flag_end: {
    const uint16_t low = (uint16_t)(registers->dp + 0x63u);
    const uint16_t high = (uint16_t)(low + 1u);
    if (!NativeSpanStepAllowed(&span, cpu, 4u + direct_penalty, *lufia2_native_span_timing.deadline) || !Lufia2DecompIsWramByte(low) ||
        !Lufia2DecompIsWramByte(high))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f14u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xe0u, Lufia2DecompReadData(registers, low, high, true), false);
    NativeSpanStep(&span, registers, cpu, 4u + direct_penalty, 0x8f16u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
finish_flag: {
    const bool taken = registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f16u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x8f21u : 0x8f18u);
    if (taken)
        goto finished;
}
advance_flag_source:
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f18u, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa0u, (uint16_t)(registers->y + 1u), false);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8f19u);
wrap_flag_source: {
    const bool taken = registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f19u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x8f2bu : 0x8f1bu);
    if (taken)
        goto finished;
}
count_flags: {
    const uint16_t low = (uint16_t)(registers->dp + 0x66u);
    const uint16_t high = (uint16_t)(low + 1u);
    if (!NativeSpanStepAllowed(&span, cpu, 5u + direct_penalty, *lufia2_native_span_timing.deadline) || !Lufia2DecompIsWramByte(low))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f1bu, 2u, span.instructions != 0u);
    Lufia2DecompModifyWram(registers, 0xc6u, low, high, false);
    NativeSpanStep(&span, registers, cpu, 5u + direct_penalty, 0x8f1du);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
repeat_flag: {
    const bool taken = !registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f1du, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x8efau : 0x8f1fu);
    if (taken)
        goto finished;
}
resume_control:
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f1fu, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, 3u, 0x8eefu);
    goto finished;
restore_bank:
    if (!NativeSpanStepAllowed(&span, cpu, 4u, *lufia2_native_span_timing.deadline) || registers->sp < 0x1f00u || registers->sp > 0x1ffeu)
        goto finished;
    Lufia2SpanFetch(registers, 0x808f21u, 1u, span.instructions != 0u);
    registers->db = registers->read(registers->mem, ++registers->sp);
    registers->z = registers->db == 0u;
    registers->n = (registers->db & 0x80u) != 0u;
    NativeSpanStep(&span, registers, cpu, 4u, 0x8f22u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
restore_status:
    if (!NativeSpanStepAllowed(&span, cpu, 4u, *lufia2_native_span_timing.deadline) || registers->sp < 0x1f00u || registers->sp > 0x1ffeu)
        goto finished;
    Lufia2SpanFetch(registers, 0x808f22u, 1u, span.instructions != 0u);
    interp816_setFlags(registers, registers->read(registers->mem, ++registers->sp));
    NativeSpanStep(&span, registers, cpu, 4u, 0x8f23u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
return_long:
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *lufia2_native_span_timing.deadline) || registers->sp < 0x1f00u || registers->sp > 0x1ffcu)
        goto finished;
    Lufia2SpanFetch(registers, 0x808f23u, 1u, span.instructions != 0u);
    {
        uint16_t address = registers->read(registers->mem, ++registers->sp);
        address |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
        registers->k = registers->read(registers->mem, ++registers->sp);
        NativeSpanStep(&span, registers, cpu, 6u, (uint16_t)(address + 1u));
        NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    }
    goto finished;
reset_control_source:
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f24u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa0u, 0x8000u, false);
    NativeSpanStep(&span, registers, cpu, 3u, 0x8f27u);
advance_control_bank: {
    const uint16_t low = (uint16_t)(registers->dp + 0x5fu);
    const uint16_t high = (uint16_t)(low + 1u);
    if (!NativeSpanStepAllowed(&span, cpu, 5u + direct_penalty, *lufia2_native_span_timing.deadline) || !Lufia2DecompIsWramByte(low))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f27u, 2u, span.instructions != 0u);
    Lufia2DecompModifyWram(registers, 0xe6u, low, high, false);
    NativeSpanStep(&span, registers, cpu, 5u + direct_penalty, 0x8f29u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
resume_control_suffix:
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f29u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, 3u, 0x8ef4u);
    goto finished;
reset_flag_source:
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f2bu, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa0u, 0x8000u, false);
    NativeSpanStep(&span, registers, cpu, 3u, 0x8f2eu);
advance_flag_bank: {
    const uint16_t low = (uint16_t)(registers->dp + 0x5fu);
    const uint16_t high = (uint16_t)(low + 1u);
    if (!NativeSpanStepAllowed(&span, cpu, 5u + direct_penalty, *lufia2_native_span_timing.deadline) || !Lufia2DecompIsWramByte(low))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f2eu, 2u, span.instructions != 0u);
    Lufia2DecompModifyWram(registers, 0xe6u, low, high, false);
    NativeSpanStep(&span, registers, cpu, 5u + direct_penalty, 0x8f30u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
resume_flag_counter:
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f30u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, 3u, 0x8f1bu);
    goto finished;
finished:
    return CompleteNativeSpan(&span, step_count);
}
#if defined(_MSC_VER)
__declspec(noinline)
#elif defined(__GNUC__)
__attribute__((noinline))
#endif
static int Lufia2DecompRunDecompressReference(Interp816 *registers, CpuState *cpu, uint32_t pc,
                                              uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
                                              unsigned step_budget, long *step_count) {
    const uint32_t alias = pc >= 0x808fe8u ? 0xa4u : 0u;
    const uint32_t logical_pc = pc - alias;
    uint32_t end_pc;
    if (logical_pc >= 0x808f44u && logical_pc < 0x808f5cu)
        end_pc = 0x808f5cu;
    else if (logical_pc >= 0x808f5cu && logical_pc < 0x808f66u)
        end_pc = 0x808f66u;
    else if (logical_pc >= 0x808f66u && logical_pc < 0x808f69u)
        end_pc = 0x808f69u;
    else if (logical_pc >= 0x808f69u && logical_pc < 0x808f6fu)
        end_pc = 0x808f6fu;
    else if (logical_pc >= 0x808f6fu && logical_pc < 0x808f93u)
        end_pc = 0x808f93u;
    else
        return 0;
    const bool changing_width = logical_pc == 0x808f53u || logical_pc == 0x808f6bu || logical_pc == 0x808f80u;
    const bool byte_entry = logical_pc < 0x808f55u || (logical_pc >= 0x808f6du && logical_pc < 0x808f82u);
    if (!cpu || !cpu->ram || registers->e || registers->xf || !step_budget ||
        (!changing_width && registers->mf != byte_entry) || registers->waiting || registers->stopped ||
        registers->nmiWanted || registers->irqWanted ||
        (logical_pc + 1u < end_pc && !Lufia2DecompFrameRangeQuiet(pc + 1u, end_pc + alias)))
        return 0;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 1u, &offset);
    const unsigned delta = logical_pc - 0x808f44u;
    if (!cart || offset < delta)
        return 0;
    const unsigned first = offset - delta;
    const uint8_t work_bank = alias ? 0x7fu : 0x7eu;
    if (cart->romSize < first + 79u ||
        Lufia2CodeDiffers(cart, first,
               "\xc8\xf0\xeb\xeb\xb7\x5d\x29\x0f\xf0\x21\x1a\x85\x56\xb7\x5d\xc2\x20\x4a\x4a\x4a\x4a\x09\x00"
               "\xf0\x86\x5a\x5a\x9b\x18\x65\x5a\xaa\xa5\x56\x54",
               35u) ||
        Lufia2CodeByteDiffers(cart, first + 35u, work_bank) || Lufia2CodeByteDiffers(cart, first + 36u, work_bank) ||
        Lufia2CodeDiffers(cart, first + 37u,
               "\xbb\x7a\xe2\x20\x80\xa5\xb7\x5d\xda\xaa\xc8\xf0\xc3\xb7\x5d\x85\x5b\x29\x3f\x1a\x1a\x85\x56"
               "\xc2\x20\x8a\x4a\x4a\x4a\x4a\x09\x00\xf0\x06\x5a\x2a\x06\x5a\x2a\xfa\x80\xc9",
               42u))
        return 0;
    const unsigned direct_penalty = (registers->dp & 0xffu) != 0u;
    NativeSpanState span = {BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline), step_budget, 0, 0, 0, 0};
    switch (logical_pc) {
    case 0x808f44u: goto advance_header;
    case 0x808f45u: goto header_wrapped;
    case 0x808f47u: goto exchange_header;
    case 0x808f48u: goto read_header;
    case 0x808f4au: goto mask_short_length;
    case 0x808f4cu: goto choose_long;
    case 0x808f4eu: goto increment_short_length;
    case 0x808f4fu: goto store_short_length;
    case 0x808f51u: goto read_short_offset;
    case 0x808f53u: goto widen_short_offset;
    case 0x808f55u: goto shift_short_1;
    case 0x808f56u: goto shift_short_2;
    case 0x808f57u: goto shift_short_3;
    case 0x808f58u: goto shift_short_4;
    case 0x808f59u: goto extend_short_offset;
    case 0x808f5cu: goto store_copy_destination;
    case 0x808f5eu: goto push_stream_position;
    case 0x808f5fu: goto select_copy_destination;
    case 0x808f60u: goto clear_copy_carry;
    case 0x808f61u: goto add_destination;
    case 0x808f63u: goto select_copy_source;
    case 0x808f64u: goto load_copy_count;
    case 0x808f66u: goto move_byte;
    case 0x808f69u: goto take_copy_destination;
    case 0x808f6au: goto restore_stream_position;
    case 0x808f6bu: goto narrow_copy_result;
    case 0x808f6du: goto continue_flags;
    case 0x808f6fu: goto read_long_offset;
    case 0x808f71u: goto push_copy_destination;
    case 0x808f72u: goto save_long_offset;
    case 0x808f73u: goto advance_long_header;
    case 0x808f74u: goto long_header_wrapped;
    case 0x808f76u: goto read_long_length;
    case 0x808f78u: goto store_long_bits;
    case 0x808f7au: goto mask_long_length;
    case 0x808f7cu: goto increment_long_1;
    case 0x808f7du: goto increment_long_2;
    case 0x808f7eu: goto store_long_length;
    case 0x808f80u: goto widen_long_offset;
    case 0x808f82u: goto restore_long_offset;
    case 0x808f83u: goto shift_long_1;
    case 0x808f84u: goto shift_long_2;
    case 0x808f85u: goto shift_long_3;
    case 0x808f86u: goto shift_long_4;
    case 0x808f87u: goto extend_long_offset;
    case 0x808f8au: goto shift_long_bits_1;
    case 0x808f8cu: goto rotate_long_1;
    case 0x808f8du: goto shift_long_bits_2;
    case 0x808f8fu: goto rotate_long_2;
    case 0x808f90u: goto restore_copy_destination;
    case 0x808f91u: goto begin_copy;
    default: return 0;
    }
advance_header:
    pc = 0x808f44u;
    goto advance_stream;
header_wrapped:
    pc = 0x808f45u;
    goto branch_zero;
exchange_header:
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f47u + alias, 1u, span.instructions != 0u);
    registers->a = (uint16_t)((registers->a << 8) | (registers->a >> 8));
    registers->z = (uint8_t)registers->a == 0u;
    registers->n = (registers->a & 0x80u) != 0u;
    NativeSpanStep(&span, registers, cpu, 3u, (uint16_t)(0x8f48u + alias));
read_header:
    pc = 0x808f48u;
    goto read_stream;
mask_short_length:
    pc = 0x808f4au;
    goto mask_length;
choose_long:
    pc = 0x808f4cu;
    goto branch_zero;
increment_short_length:
    pc = 0x808f4eu;
    goto increment_length;
store_short_length:
    pc = 0x808f4fu;
    goto direct_operand;
read_short_offset:
    pc = 0x808f51u;
    goto read_stream;
widen_short_offset:
    pc = 0x808f53u;
    goto change_width;
shift_short_1:
    pc = 0x808f55u;
    goto shift_offset;
shift_short_2:
    pc = 0x808f56u;
    goto shift_offset;
shift_short_3:
    pc = 0x808f57u;
    goto shift_offset;
shift_short_4:
    pc = 0x808f58u;
    goto shift_offset;
extend_short_offset:
    pc = 0x808f59u;
    goto extend_offset;
store_copy_destination:
    pc = 0x808f5cu;
    goto direct_operand;
push_stream_position:
    pc = 0x808f5eu;
    goto push_index;
select_copy_destination:
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f5fu + alias, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa0u, registers->x, false);
    NativeSpanStep(&span, registers, cpu, 2u, (uint16_t)(0x8f60u + alias));
clear_copy_carry:
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f60u + alias, 1u, span.instructions != 0u);
    registers->c = false;
    NativeSpanStep(&span, registers, cpu, 2u, (uint16_t)(0x8f61u + alias));
add_destination:
    pc = 0x808f61u;
    goto direct_operand;
select_copy_source:
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f63u + alias, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, registers->a, false);
    NativeSpanStep(&span, registers, cpu, 2u, (uint16_t)(0x8f64u + alias));
load_copy_count:
    pc = 0x808f64u;
    goto direct_operand;
move_byte:
    if (!NativeSpanStepAllowed(&span, cpu, 7u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f66u + alias, 3u, span.instructions != 0u);
    registers->db = work_bank;
    registers->write(registers->mem, ((uint32_t)work_bank << 16) | registers->y,
                     registers->read(registers->mem, ((uint32_t)work_bank << 16) | registers->x));
    registers->a = (uint16_t)(registers->a - 1u);
    registers->x = (uint16_t)(registers->x + 1u);
    registers->y = (uint16_t)(registers->y + 1u);
    NativeSpanStep(&span, registers, cpu, 7u,
                   (uint16_t)((registers->a == 0xffffu ? 0x8f69u : 0x8f66u) + alias));
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
take_copy_destination:
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f69u + alias, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, registers->y, false);
    NativeSpanStep(&span, registers, cpu, 2u, (uint16_t)(0x8f6au + alias));
restore_stream_position:
    pc = 0x808f6au;
    goto pull_index;
narrow_copy_result:
    pc = 0x808f6bu;
    goto change_width;
continue_flags:
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f6du + alias, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, 3u, (uint16_t)(0x8f14u + alias));
    goto finished;
read_long_offset:
    pc = 0x808f6fu;
    goto read_stream;
push_copy_destination:
    pc = 0x808f71u;
    goto push_index;
save_long_offset:
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f72u + alias, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, registers->a, false);
    NativeSpanStep(&span, registers, cpu, 2u, (uint16_t)(0x8f73u + alias));
advance_long_header:
    pc = 0x808f73u;
    goto advance_stream;
long_header_wrapped:
    pc = 0x808f74u;
    goto branch_zero;
read_long_length:
    pc = 0x808f76u;
    goto read_stream;
store_long_bits:
    pc = 0x808f78u;
    goto direct_operand;
mask_long_length:
    pc = 0x808f7au;
    goto mask_length;
increment_long_1:
    pc = 0x808f7cu;
    goto increment_length;
increment_long_2:
    pc = 0x808f7du;
    goto increment_length;
store_long_length:
    pc = 0x808f7eu;
    goto direct_operand;
widen_long_offset:
    pc = 0x808f80u;
    goto change_width;
restore_long_offset:
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f82u + alias, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, registers->x, false);
    NativeSpanStep(&span, registers, cpu, 2u, (uint16_t)(0x8f83u + alias));
shift_long_1:
    pc = 0x808f83u;
    goto shift_offset;
shift_long_2:
    pc = 0x808f84u;
    goto shift_offset;
shift_long_3:
    pc = 0x808f85u;
    goto shift_offset;
shift_long_4:
    pc = 0x808f86u;
    goto shift_offset;
extend_long_offset:
    pc = 0x808f87u;
    goto extend_offset;
shift_long_bits_1:
    pc = 0x808f8au;
    goto direct_operand;
rotate_long_1:
    pc = 0x808f8cu;
    goto rotate_offset;
shift_long_bits_2:
    pc = 0x808f8du;
    goto direct_operand;
rotate_long_2:
    pc = 0x808f8fu;
    goto rotate_offset;
restore_copy_destination:
    pc = 0x808f90u;
    goto pull_index;
begin_copy:
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x808f91u + alias, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, 3u, (uint16_t)(0x8f5cu + alias));
    goto finished;
advance_stream:
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, pc + alias, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa0u, (uint16_t)(registers->y + 1u), false);
    NativeSpanStep(&span, registers, cpu, 2u, (uint16_t)(pc + alias + 1u));
    if (pc == 0x808f44u)
        goto header_wrapped;
    goto long_header_wrapped;
branch_zero: {
    const unsigned cycles = registers->z ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, pc + alias, 2u, span.instructions != 0u);
    const uint32_t target = pc == 0x808f45u ? 0x808f32u : pc == 0x808f4cu ? 0x808f6fu : 0x808f39u;
    NativeSpanStep(&span, registers, cpu, cycles, (uint16_t)((registers->z ? target : pc + 2u) + alias));
    if (registers->z)
        goto finished;
    if (pc == 0x808f45u)
        goto exchange_header;
    if (pc == 0x808f4cu)
        goto increment_short_length;
    goto read_long_length;
}
read_stream: {
    const uint16_t low = (uint16_t)(registers->dp + 0x5du);
    const uint16_t high = (uint16_t)(low + 1u);
    const uint16_t bank = (uint16_t)(low + 2u);
    const unsigned cycles = 6u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) || !Lufia2DecompIsWramByte(low) ||
        !Lufia2DecompIsWramByte(high) || !Lufia2DecompIsWramByte(bank))
        goto finished;
    const uint32_t pointer =
        cpu->ram[low] | ((uint32_t)cpu->ram[high] << 8) | ((uint32_t)cpu->ram[bank] << 16);
    if (!Lufia2DecompIsDecompressSourceByte(cart, (pointer + registers->y) & 0xffffffu))
        goto finished;
    Lufia2SpanFetch(registers, pc + alias, 2u, span.instructions != 0u);
    uint32_t address = Lufia2DecompReadData(registers, low, high, true);
    address |= (uint32_t)registers->read(registers->mem, bank) << 16;
    address = (address + registers->y) & 0xffffffu;
    Lufia2DecompApplyOperand(registers, 0xa9u, registers->read(registers->mem, address), true);
    NativeSpanStep(&span, registers, cpu, cycles, (uint16_t)(pc + alias + 2u));
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    if (pc == 0x808f48u)
        goto mask_short_length;
    if (pc == 0x808f51u)
        goto widen_short_offset;
    if (pc == 0x808f6fu)
        goto push_copy_destination;
    goto store_long_bits;
}
increment_length:
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, pc + alias, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, (uint8_t)(registers->a + 1u), true);
    NativeSpanStep(&span, registers, cpu, 2u, (uint16_t)(pc + alias + 1u));
    if (pc == 0x808f4eu)
        goto store_short_length;
    if (pc == 0x808f7cu)
        goto increment_long_2;
    goto store_long_length;
mask_length:
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, pc + alias, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x29u, pc == 0x808f4au ? 0x0fu : 0x3fu, true);
    NativeSpanStep(&span, registers, cpu, 2u, (uint16_t)(pc + alias + 2u));
    if (pc == 0x808f4au)
        goto choose_long;
    goto increment_long_1;
change_width:
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, pc + alias, 2u, span.instructions != 0u);
    registers->mf = pc == 0x808f6bu;
    NativeSpanStep(&span, registers, cpu, 3u, (uint16_t)(pc + alias + 2u));
    if (pc == 0x808f53u)
        goto shift_short_1;
    if (pc == 0x808f6bu)
        goto continue_flags;
    goto restore_long_offset;
shift_offset:
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, pc + alias, 1u, span.instructions != 0u);
    registers->c = (registers->a & 1u) != 0u;
    Lufia2DecompApplyOperand(registers, 0xa9u, registers->a >> 1, false);
    NativeSpanStep(&span, registers, cpu, 2u, (uint16_t)(pc + alias + 1u));
    switch (pc) {
    case 0x808f55u: goto shift_short_2;
    case 0x808f56u: goto shift_short_3;
    case 0x808f57u: goto shift_short_4;
    case 0x808f58u: goto extend_short_offset;
    case 0x808f83u: goto shift_long_2;
    case 0x808f84u: goto shift_long_3;
    case 0x808f85u: goto shift_long_4;
    default: goto extend_long_offset;
    }
extend_offset:
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, pc + alias, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x09u, 0xf000u, false);
    NativeSpanStep(&span, registers, cpu, 3u, (uint16_t)(pc + alias + 3u));
    if (pc == 0x808f59u)
        goto finished;
    goto shift_long_bits_1;
rotate_offset: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, pc + alias, 1u, span.instructions != 0u);
    const uint16_t value = (uint16_t)((registers->a << 1) | registers->c);
    registers->c = (registers->a & 0x8000u) != 0u;
    Lufia2DecompApplyOperand(registers, 0xa9u, value, false);
    NativeSpanStep(&span, registers, cpu, 2u, (uint16_t)(pc + alias + 1u));
    if (pc == 0x808f8cu)
        goto shift_long_bits_2;
    goto restore_copy_destination;
}
push_index:
    if (!NativeSpanStepAllowed(&span, cpu, 4u, *lufia2_native_span_timing.deadline) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    Lufia2SpanFetch(registers, pc + alias, 1u, span.instructions != 0u);
    {
        const uint16_t value = pc == 0x808f5eu ? registers->y : registers->x;
        registers->write(registers->mem, registers->sp--, (uint8_t)(value >> 8));
        registers->write(registers->mem, registers->sp--, (uint8_t)value);
    }
    NativeSpanStep(&span, registers, cpu, 4u, (uint16_t)(pc + alias + 1u));
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    if (pc == 0x808f5eu)
        goto select_copy_destination;
    goto save_long_offset;
pull_index:
    if (!NativeSpanStepAllowed(&span, cpu, 5u, *lufia2_native_span_timing.deadline) || registers->sp < 0x1f00u || registers->sp > 0x1ffdu)
        goto finished;
    Lufia2SpanFetch(registers, pc + alias, 1u, span.instructions != 0u);
    {
        uint16_t value = registers->read(registers->mem, ++registers->sp);
        value |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
        Lufia2DecompApplyOperand(registers, pc == 0x808f6au ? 0xa0u : 0xa2u, value, false);
    }
    NativeSpanStep(&span, registers, cpu, 5u, (uint16_t)(pc + alias + 1u));
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    if (pc == 0x808f6au)
        goto narrow_copy_result;
    goto begin_copy;
direct_operand: {
    const bool shift = pc == 0x808f8au || pc == 0x808f8du;
    const bool word = shift || pc == 0x808f5cu || pc == 0x808f61u || pc == 0x808f64u;
    const unsigned displacement = pc == 0x808f78u                                 ? 0x5bu
                                  : (shift || pc == 0x808f5cu || pc == 0x808f61u) ? 0x5au
                                                                                  : 0x56u;
    const uint16_t low = (uint16_t)(registers->dp + displacement);
    const uint16_t high = (uint16_t)(low + 1u);
    const unsigned cycles = (shift ? 7u : word ? 4u : 3u) + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) || !Lufia2DecompIsWramByte(low) ||
        (word && !Lufia2DecompIsWramByte(high)))
        goto finished;
    Lufia2SpanFetch(registers, pc + alias, 2u, span.instructions != 0u);
    if (shift)
        Lufia2DecompModifyWram(registers, 0x06u, low, high, true);
    else if (pc == 0x808f61u || pc == 0x808f64u)
        Lufia2DecompApplyOperand(registers, pc == 0x808f61u ? 0x69u : 0xa9u,
                                 Lufia2DecompReadData(registers, low, high, true), false);
    else
        Lufia2DecompWriteData(registers, low, high, pc == 0x808f5cu ? registers->x : registers->a, word);
    NativeSpanStep(&span, registers, cpu, cycles, (uint16_t)(pc + alias + 2u));
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    switch (pc) {
    case 0x808f4fu: goto read_short_offset;
    case 0x808f5cu: goto push_stream_position;
    case 0x808f61u: goto select_copy_source;
    case 0x808f64u: goto finished;
    case 0x808f78u: goto mask_long_length;
    case 0x808f7eu: goto widen_long_offset;
    case 0x808f8au: goto rotate_long_1;
    default: goto rotate_long_2;
    }
}
finished:
    return CompleteNativeSpan(&span, step_count);
}
#if defined(_MSC_VER)
__declspec(noinline)
#elif defined(__GNUC__)
__attribute__((noinline))
#endif
int Lufia2DecompRunDecompressSpan(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count) {
    if (pc == 0x808efau || pc == 0x808efcu || pc == 0x808f40u || pc == 0x808f42u)
        return Lufia2DecompRunDecompressTail(registers, cpu, pc, opcode,
            dynamic_epoch, write_epoch, step_budget, step_count);
    if (pc >= 0x808f44u)
        return Lufia2DecompRunDecompressReference(registers, cpu, pc, opcode,
            dynamic_epoch, write_epoch, step_budget, step_count);
    return Lufia2DecompRunDecompressLiteral(registers, cpu, pc, opcode,
        dynamic_epoch, write_epoch, step_budget, step_count);
}

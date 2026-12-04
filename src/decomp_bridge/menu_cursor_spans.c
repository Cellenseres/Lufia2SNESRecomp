#include "menu_cursor_spans.h"

#include "menu_cursor_span_support.h"

#if defined(_MSC_VER)
__declspec(noinline)
#elif defined(__GNUC__)
__attribute__((noinline))
#endif
static int Lufia2DecompRunMenuPresentDisplaySpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
                                                 uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
                                                 unsigned step_budget, long *step_count, const uint64_t *deadline) {
    uint32_t end_pc;
    if (pc >= 0x828704u && pc < 0x82870bu)
        end_pc = 0x82870bu;
    else if (pc >= 0x82870bu && pc < 0x82870fu)
        end_pc = 0x82870fu;
    else if (pc >= 0x82870fu && pc < 0x828713u)
        end_pc = 0x828713u;
    else if (pc >= 0x828713u && pc < 0x82871bu)
        end_pc = 0x82871bu;
    else if (pc >= 0x82871bu && pc < 0x82871fu)
        end_pc = 0x82871fu;
    else if (pc >= 0x82871fu && pc < 0x828720u)
        end_pc = 0x828720u;
    else
        return 0;
    bool width_neutral = false;
    bool byte_accumulator = false;
    switch (pc) {
    case 0x828704u: byte_accumulator = true; break;
    case 0x828707u: byte_accumulator = true; break;
    case 0x828709u: byte_accumulator = true; break;
    case 0x82870bu: byte_accumulator = true; break;
    case 0x82870fu: byte_accumulator = true; break;
    case 0x828713u: byte_accumulator = true; break;
    case 0x828715u: byte_accumulator = true; break;
    case 0x828717u: byte_accumulator = true; break;
    case 0x828719u: byte_accumulator = true; break;
    case 0x82871bu: byte_accumulator = true; break;
    case 0x82871fu: width_neutral = true; break;
    default: break;
    }
    if (!MenuCursorReady(registers, cpu, step_budget, false, byte_accumulator,
            width_neutral, pc, end_pc))
        return 0;
    const Cart *cart = MenuCursorRom(registers, pc, opcode, 0x828704u,
        "\xa2\xff\xff\x86\x4a\x86\x4c\x22\xcf\x8b\x86\x22\xf5\x8b\x86"
        "\xa9\x88\x85\x74\xa9\x80\x85\x72\x22\x1c\x8b\x86\x60", 28u);
    if (!cart)
        return 0;
    const unsigned direct_penalty = (registers->dp & 0xffu) != 0u;
    NativeSpanState span = {BufferSpanCycleBudget(cpu, *deadline), step_budget, 0, 0, 0, 0};
    switch (pc) {
    case 0x828704u: goto set_x;
    case 0x828707u: goto store_x_oam_first;
    case 0x828709u: goto store_x_oam_second;
    case 0x82870bu: goto call_868bcf;
    case 0x82870fu: goto call_868bf5;
    case 0x828713u: goto set_accumulator;
    case 0x828715u: goto store_request;
    case 0x828717u: goto set_accumulator_2;
    case 0x828719u: goto store_second_request;
    case 0x82871bu: goto call_868b1c;
    case 0x82871fu: goto return_caller;
    default: return 0;
    }
set_x: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828704u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, 0xffffu, false);
    NativeSpanStep(&span, registers, cpu, 3u, 0x8707u);
}
store_x_oam_first: {
    const uint32_t address = (uint16_t)(registers->dp + 0x4au);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 4u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address) ||
        !Lufia2DecompIsWramByte(high))
        goto finished;
    Lufia2SpanFetch(registers, 0x828707u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->x, true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8709u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
store_x_oam_second: {
    const uint32_t address = (uint16_t)(registers->dp + 0x4cu);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 4u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address) ||
        !Lufia2DecompIsWramByte(high))
        goto finished;
    Lufia2SpanFetch(registers, 0x828709u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->x, true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x870bu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
call_868bcf: {
    if (!NativeSpanStepAllowed(&span, cpu, 8u, *deadline) || registers->sp < 0x1f03u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x82870bu);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x82870bu, 0x22u, 0x868bcfu, true, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
call_868bf5: {
    if (!NativeSpanStepAllowed(&span, cpu, 8u, *deadline) || registers->sp < 0x1f03u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x82870fu);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x82870fu, 0x22u, 0x868bf5u, true, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
set_accumulator: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828713u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0088u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8715u);
}
store_request: {
    const uint32_t address = (uint16_t)(registers->dp + 0x74u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828715u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8717u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
set_accumulator_2: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828717u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0080u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8719u);
}
store_second_request: {
    const uint32_t address = (uint16_t)(registers->dp + 0x72u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828719u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x871bu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
call_868b1c: {
    if (!NativeSpanStepAllowed(&span, cpu, 8u, *deadline) || registers->sp < 0x1f03u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x82871bu);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x82871bu, 0x22u, 0x868b1cu, true, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
return_caller: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f00u || registers->sp > 0x1ffdu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x82871fu);
    const int cycles = Lufia2DecompRunReturn(registers, 0x82871fu, 0x60u, false, registers->mf, true);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
finished:
    return CompleteMenuCursorSpan(&span, step_count);
}

#if defined(_MSC_VER)
__declspec(noinline)
#elif defined(__GNUC__)
__attribute__((noinline))
#endif
static int Lufia2DecompRunMenuValidateCursorSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
                                                 uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
                                                 unsigned step_budget, long *step_count, const uint64_t *deadline) {
    uint32_t end_pc;
    if (pc >= 0x82898du && pc < 0x8289a0u)
        end_pc = 0x8289a0u;
    else if (pc >= 0x8289a0u && pc < 0x8289a3u)
        end_pc = 0x8289a3u;
    else if (pc >= 0x8289a3u && pc < 0x8289a4u)
        end_pc = 0x8289a4u;
    else
        return 0;
    bool width_neutral = false;
    bool byte_accumulator = false;
    switch (pc) {
    case 0x82898du: byte_accumulator = true; break;
    case 0x828990u: byte_accumulator = true; break;
    case 0x828991u: byte_accumulator = true; break;
    case 0x828992u: byte_accumulator = true; break;
    case 0x828995u: byte_accumulator = true; break;
    case 0x828998u: byte_accumulator = true; break;
    case 0x82899au: byte_accumulator = true; break;
    case 0x82899du: byte_accumulator = true; break;
    case 0x8289a0u: byte_accumulator = true; break;
    case 0x8289a3u: width_neutral = true; break;
    default: break;
    }
    if (!MenuCursorReady(registers, cpu, step_budget, false, byte_accumulator,
            width_neutral, pc, end_pc))
        return 0;
    const Cart *cart = MenuCursorRom(registers, pc, opcode, 0x82898du,
        "\xbd\xeb\x14\x0a\x18\x7d\xd9\x14\xcd\x7a\x0a\x90\x09\x9e\xd9\x14\x9e\xeb\x14\x20\xcb\x88\x60", 23u);
    if (!cart)
        return 0;
    NativeSpanState span = {BufferSpanCycleBudget(cpu, *deadline), step_budget, 0, 0, 0, 0};
    switch (pc) {
    case 0x82898du: goto load_item_row;
    case 0x828990u: goto double_accumulator;
    case 0x828991u: goto clear_carry;
    case 0x828992u: goto add_item_column;
    case 0x828995u: goto compare_party_count;
    case 0x828998u: goto branch_no_carry;
    case 0x82899au: goto clear_item_column;
    case 0x82899du: goto clear_item_row;
    case 0x8289a0u: goto call_8288cb;
    case 0x8289a3u: goto return_caller;
    default: return 0;
    }
load_item_row: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14ebu + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x14ebu >> 8) != ((0x14ebu + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x82898du, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8990u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
double_accumulator: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828990u, 1u, span.instructions != 0u);
    registers->c = (registers->a & 0x80u) != 0u;
    Lufia2DecompApplyOperand(registers, 0xa9u, (uint16_t)((registers->a << 1) & 0xffu), true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8991u);
}
clear_carry: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828991u, 1u, span.instructions != 0u);
    registers->c = false;
    NativeSpanStep(&span, registers, cpu, 2u, 0x8992u);
}
add_item_column: {
    const uint32_t address = ((((uint32_t)registers->db << 16) | 0x14d9u) + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x14d9u >> 8) != ((0x14d9u + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828992u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x69u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8995u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
compare_party_count: {
    const uint32_t address = ((((uint32_t)registers->db << 16) | 0x0a7au) + 0u) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828995u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xc9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8998u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
branch_no_carry: {
    const bool taken = !registers->c;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828998u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x89a3u : 0x899au);
    if (taken)
        goto finished;
}
clear_item_column: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14d9u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 6u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x82899au, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, 0u, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x899du);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
clear_item_row: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14ebu + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 6u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x82899du, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, 0u, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x89a0u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
call_8288cb: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x8289a0u);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x8289a0u, 0x20u, 0x8288cbu, false, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
return_caller: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f00u || registers->sp > 0x1ffdu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x8289a3u);
    const int cycles = Lufia2DecompRunReturn(registers, 0x8289a3u, 0x60u, false, registers->mf, true);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
finished:
    return CompleteMenuCursorSpan(&span, step_count);
}

#if defined(_MSC_VER)
__declspec(noinline)
#elif defined(__GNUC__)
__attribute__((noinline))
#endif
static int Lufia2DecompRunMenuAuxiliarySpritesSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
                                                   uint8_t opcode, uint64_t dynamic_epoch,
                                                   uint64_t write_epoch, unsigned step_budget,
                                                   long *step_count, const uint64_t *deadline) {
    uint32_t end_pc;
    if (pc >= 0x8289a4u && pc < 0x8289b0u)
        end_pc = 0x8289b0u;
    else if (pc >= 0x8289b0u && pc < 0x8289b4u)
        end_pc = 0x8289b4u;
    else if (pc >= 0x8289b4u && pc < 0x8289bbu)
        end_pc = 0x8289bbu;
    else if (pc >= 0x8289bbu && pc < 0x8289bcu)
        end_pc = 0x8289bcu;
    else
        return 0;
    bool width_neutral = false;
    bool byte_accumulator = false;
    switch (pc) {
    case 0x8289a4u: byte_accumulator = true; break;
    case 0x8289a6u: byte_accumulator = true; break;
    case 0x8289a8u: byte_accumulator = true; break;
    case 0x8289aau: byte_accumulator = true; break;
    case 0x8289adu: byte_accumulator = true; break;
    case 0x8289b0u: byte_accumulator = true; break;
    case 0x8289b4u: byte_accumulator = true; break;
    case 0x8289b5u: byte_accumulator = true; break;
    case 0x8289b7u: byte_accumulator = true; break;
    case 0x8289b9u: byte_accumulator = true; break;
    case 0x8289bbu: width_neutral = true; break;
    default: break;
    }
    bool byte_index = false;
    switch (pc) {
    case 0x8289a6u:
    case 0x8289a8u:
    case 0x8289aau:
    case 0x8289adu:
    case 0x8289b0u:
    case 0x8289b4u:
    case 0x8289b5u:
    case 0x8289b7u:
    case 0x8289b9u: byte_index = true; break;
    default: break;
    }
    if (!MenuCursorReady(registers, cpu, step_budget, byte_index, byte_accumulator,
            width_neutral, pc, end_pc))
        return 0;
    const Cart *cart = MenuCursorRom(registers, pc, opcode, 0x8289a4u,
        "\xe2\x10\xa0\x0a\xa2\x05\x9e\xd4\x14\x9e\xe6\x14\x22\xda\x8c"
        "\x86\xe8\xe0\x10\xd0\xf1\xc2\x10\x60", 24u);
    if (!cart)
        return 0;
    NativeSpanState span = {BufferSpanCycleBudget(cpu, *deadline), step_budget, 0, 0, 0, 0};
    switch (pc) {
    case 0x8289a4u: goto narrow_indices;
    case 0x8289a6u: goto set_y;
    case 0x8289a8u: goto set_x;
    case 0x8289aau: goto clear_sprite_column;
    case 0x8289adu: goto clear_sprite_row;
    case 0x8289b0u: goto call_868cda;
    case 0x8289b4u: goto next_x;
    case 0x8289b5u: goto compare_x;
    case 0x8289b7u: goto branch_different;
    case 0x8289b9u: goto widen_indices;
    case 0x8289bbu: goto return_caller;
    default: return 0;
    }
narrow_indices: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289a4u, 2u, span.instructions != 0u);
    interp816_setFlags(registers, interp816_getFlags(registers) | 0x10u);
    NativeSpanStep(&span, registers, cpu, 3u, 0x89a6u);
}
set_y: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289a6u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa0u, 0x000au, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x89a8u);
}
set_x: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289a8u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, 0x0005u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x89aau);
}
clear_sprite_column: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14d4u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 5u + ((0x14d4u >> 8) != ((0x14d4u + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289aau, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, 0u, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x89adu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
clear_sprite_row: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14e6u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 5u + ((0x14e6u >> 8) != ((0x14e6u + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289adu, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, 0u, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x89b0u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
call_868cda: {
    if (!NativeSpanStepAllowed(&span, cpu, 8u, *deadline) || registers->sp < 0x1f03u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x8289b0u);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x8289b0u, 0x22u, 0x868cdau, true, true, true);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
next_x: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289b4u, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, (uint8_t)((uint16_t)(registers->x + 1u)), true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x89b5u);
}
compare_x: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289b5u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xe0u, 0x0010u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x89b7u);
}
branch_different: {
    const bool taken = !registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289b7u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x89aau : 0x89b9u);
    if (taken)
        goto finished;
}
widen_indices: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289b9u, 2u, span.instructions != 0u);
    interp816_setFlags(registers, interp816_getFlags(registers) & ~0x10u);
    NativeSpanStep(&span, registers, cpu, 3u, 0x89bbu);
    goto finished;
}
return_caller: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f00u || registers->sp > 0x1ffdu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x8289bbu);
    const int cycles = Lufia2DecompRunReturn(registers, 0x8289bbu, 0x60u, false, registers->mf, true);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
finished:
    return CompleteMenuCursorSpan(&span, step_count);
}

#if defined(_MSC_VER)
__declspec(noinline)
#elif defined(__GNUC__)
__attribute__((noinline))
#endif
static int Lufia2DecompRunMenuReplaceCursorSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
                                                uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
                                                unsigned step_budget, long *step_count, const uint64_t *deadline) {
    uint32_t end_pc;
    if (pc >= 0x8289bcu && pc < 0x8289c0u)
        end_pc = 0x8289c0u;
    else if (pc >= 0x8289c0u && pc < 0x8289c3u)
        end_pc = 0x8289c3u;
    else if (pc >= 0x8289c3u && pc < 0x8289c4u)
        end_pc = 0x8289c4u;
    else
        return 0;
    bool width_neutral = false;
    bool byte_accumulator = false;
    switch (pc) {
    case 0x8289bcu: byte_accumulator = true; break;
    case 0x8289bfu: byte_accumulator = true; break;
    case 0x8289c0u: byte_accumulator = true; break;
    case 0x8289c3u: width_neutral = true; break;
    default: break;
    }
    if (!MenuCursorReady(registers, cpu, step_budget, false, byte_accumulator,
            width_neutral, pc, end_pc))
        return 0;
    const Cart *cart = MenuCursorRom(registers, pc, opcode, 0x8289bcu,
        "\x9e\xd8\x11\xbb\x20\x5b\x89\x60", 8u);
    if (!cart)
        return 0;
    NativeSpanState span = {BufferSpanCycleBudget(cpu, *deadline), step_budget, 0, 0, 0, 0};
    switch (pc) {
    case 0x8289bcu: goto clear_sprite_active;
    case 0x8289bfu: goto copy_y_to_x;
    case 0x8289c0u: goto call_82895b;
    case 0x8289c3u: goto return_caller;
    default: return 0;
    }
clear_sprite_active: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x11d8u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 6u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289bcu, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, 0u, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x89bfu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
copy_y_to_x: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289bfu, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, registers->y, false);
    NativeSpanStep(&span, registers, cpu, 2u, 0x89c0u);
    goto finished;
}
call_82895b: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x8289c0u);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x8289c0u, 0x20u, 0x82895bu, false, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
return_caller: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f00u || registers->sp > 0x1ffdu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x8289c3u);
    const int cycles = Lufia2DecompRunReturn(registers, 0x8289c3u, 0x60u, false, registers->mf, true);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
finished:
    return CompleteMenuCursorSpan(&span, step_count);
}

#if defined(_MSC_VER)
__declspec(noinline)
#elif defined(__GNUC__)
__attribute__((noinline))
#endif
static int Lufia2DecompRunMenuCursorPairSpan(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                             uint64_t dynamic_epoch, uint64_t write_epoch,
                                             unsigned step_budget, long *step_count, const uint64_t *deadline) {
    uint32_t end_pc;
    if (pc >= 0x8289c4u && pc < 0x8289d1u)
        end_pc = 0x8289d1u;
    else if (pc >= 0x8289d1u && pc < 0x8289d4u)
        end_pc = 0x8289d4u;
    else if (pc >= 0x8289d4u && pc < 0x8289e1u)
        end_pc = 0x8289e1u;
    else if (pc >= 0x8289e1u && pc < 0x8289e4u)
        end_pc = 0x8289e4u;
    else if (pc >= 0x8289e4u && pc < 0x8289e8u)
        end_pc = 0x8289e8u;
    else if (pc >= 0x8289e8u && pc < 0x8289ebu)
        end_pc = 0x8289ebu;
    else if (pc >= 0x8289ebu && pc < 0x8289ecu)
        end_pc = 0x8289ecu;
    else
        return 0;
    bool width_neutral = false;
    bool byte_accumulator = false;
    switch (pc) {
    case 0x8289c4u: byte_accumulator = true; break;
    case 0x8289c6u: byte_accumulator = true; break;
    case 0x8289c8u: byte_accumulator = true; break;
    case 0x8289cau: byte_accumulator = true; break;
    case 0x8289ccu: byte_accumulator = true; break;
    case 0x8289cfu: byte_accumulator = true; break;
    case 0x8289d1u: byte_accumulator = true; break;
    case 0x8289d4u: byte_accumulator = true; break;
    case 0x8289d6u: byte_accumulator = true; break;
    case 0x8289d7u: byte_accumulator = true; break;
    case 0x8289d8u: byte_accumulator = true; break;
    case 0x8289d9u: byte_accumulator = true; break;
    case 0x8289dau: byte_accumulator = true; break;
    case 0x8289dbu: byte_accumulator = true; break;
    case 0x8289ddu: byte_accumulator = true; break;
    case 0x8289dfu: byte_accumulator = true; break;
    case 0x8289e1u: byte_accumulator = true; break;
    case 0x8289e4u: byte_accumulator = true; break;
    case 0x8289e6u: byte_accumulator = true; break;
    case 0x8289e8u: byte_accumulator = true; break;
    case 0x8289ebu: width_neutral = true; break;
    default: break;
    }
    if (!MenuCursorReady(registers, cpu, step_budget, false, byte_accumulator,
            width_neutral, pc, end_pc))
        return 0;
    const Cart *cart = MenuCursorRom(registers, pc, opcode, 0x8289c4u,
        "\x86\x58\x84\x5a\xa5\x57\xd0\x05\x9e\xd8\x11\x80\x03\x20\x5b\x89\xa6\x5a\xca\xca\xca\xca\xca"
        "\x86\x63\xa5\x56\xa6\x5a\x20\x5b\x89\xa4\x54\xa6\x63\x20\x1e\x89\x60", 40u);
    if (!cart)
        return 0;
    const unsigned direct_penalty = (registers->dp & 0xffu) != 0u;
    NativeSpanState span = {BufferSpanCycleBudget(cpu, *deadline), step_budget, 0, 0, 0, 0};
    switch (pc) {
    case 0x8289c4u: goto store_x_first_word;
    case 0x8289c6u: goto store_y_second_word;
    case 0x8289c8u: goto load_pair_second_style;
    case 0x8289cau: goto branch_different;
    case 0x8289ccu: goto clear_sprite_active;
    case 0x8289cfu: goto skip_ahead;
    case 0x8289d1u: goto call_82895b;
    case 0x8289d4u: goto load_x_second_word;
    case 0x8289d6u: goto previous_x;
    case 0x8289d7u: goto previous_x_2;
    case 0x8289d8u: goto previous_x_3;
    case 0x8289d9u: goto previous_x_4;
    case 0x8289dau: goto previous_x_5;
    case 0x8289dbu: goto store_x_pair_item;
    case 0x8289ddu: goto load_pair_style;
    case 0x8289dfu: goto load_x_second_word_2;
    case 0x8289e1u: goto call_82895b_2;
    case 0x8289e4u: goto load_y_pair_grid;
    case 0x8289e6u: goto load_x_pair_item;
    case 0x8289e8u: goto call_82891e;
    case 0x8289ebu: goto return_caller;
    default: return 0;
    }
store_x_first_word: {
    const uint32_t address = (uint16_t)(registers->dp + 0x58u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 4u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address) ||
        !Lufia2DecompIsWramByte(high))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289c4u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->x, true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x89c6u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
store_y_second_word: {
    const uint32_t address = (uint16_t)(registers->dp + 0x5au);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 4u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address) ||
        !Lufia2DecompIsWramByte(high))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289c6u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->y, true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x89c8u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
load_pair_second_style: {
    const uint32_t address = (uint16_t)(registers->dp + 0x57u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289c8u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x89cau);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
branch_different: {
    const bool taken = !registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289cau, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x89d1u : 0x89ccu);
    if (taken)
        goto finished;
}
clear_sprite_active: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x11d8u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 6u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289ccu, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, 0u, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x89cfu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
skip_ahead: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289cfu, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, 3u, 0x89d4u);
    goto finished;
}
call_82895b: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x8289d1u);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x8289d1u, 0x20u, 0x82895bu, false, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
load_x_second_word: {
    const uint32_t address = (uint16_t)(registers->dp + 0x5au);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 4u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address) ||
        !Lufia2DecompIsDecompressSourceByte(cart, high))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289d4u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, Lufia2DecompReadData(registers, address, high, true), false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x89d6u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
previous_x: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289d6u, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, (uint16_t)(registers->x - 1u), false);
    NativeSpanStep(&span, registers, cpu, 2u, 0x89d7u);
}
previous_x_2: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289d7u, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, (uint16_t)(registers->x - 1u), false);
    NativeSpanStep(&span, registers, cpu, 2u, 0x89d8u);
}
previous_x_3: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289d8u, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, (uint16_t)(registers->x - 1u), false);
    NativeSpanStep(&span, registers, cpu, 2u, 0x89d9u);
}
previous_x_4: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289d9u, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, (uint16_t)(registers->x - 1u), false);
    NativeSpanStep(&span, registers, cpu, 2u, 0x89dau);
}
previous_x_5: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289dau, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, (uint16_t)(registers->x - 1u), false);
    NativeSpanStep(&span, registers, cpu, 2u, 0x89dbu);
}
store_x_pair_item: {
    const uint32_t address = (uint16_t)(registers->dp + 0x63u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 4u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address) ||
        !Lufia2DecompIsWramByte(high))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289dbu, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->x, true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x89ddu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
load_pair_style: {
    const uint32_t address = (uint16_t)(registers->dp + 0x56u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289ddu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x89dfu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
load_x_second_word_2: {
    const uint32_t address = (uint16_t)(registers->dp + 0x5au);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 4u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address) ||
        !Lufia2DecompIsDecompressSourceByte(cart, high))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289dfu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, Lufia2DecompReadData(registers, address, high, true), false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x89e1u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
call_82895b_2: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x8289e1u);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x8289e1u, 0x20u, 0x82895bu, false, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
load_y_pair_grid: {
    const uint32_t address = (uint16_t)(registers->dp + 0x54u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 4u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address) ||
        !Lufia2DecompIsDecompressSourceByte(cart, high))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289e4u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa0u, Lufia2DecompReadData(registers, address, high, true), false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x89e6u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
load_x_pair_item: {
    const uint32_t address = (uint16_t)(registers->dp + 0x63u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 4u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address) ||
        !Lufia2DecompIsDecompressSourceByte(cart, high))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289e6u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, Lufia2DecompReadData(registers, address, high, true), false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x89e8u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
call_82891e: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x8289e8u);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x8289e8u, 0x20u, 0x82891eu, false, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
return_caller: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f00u || registers->sp > 0x1ffdu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x8289ebu);
    const int cycles = Lufia2DecompRunReturn(registers, 0x8289ebu, 0x60u, false, registers->mf, true);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
finished:
    return CompleteMenuCursorSpan(&span, step_count);
}

#if defined(_MSC_VER)
__declspec(noinline)
#elif defined(__GNUC__)
__attribute__((noinline))
#endif
static int Lufia2DecompRunMenuMoveCursorPairSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
                                                 uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
                                                 unsigned step_budget, long *step_count, const uint64_t *deadline) {
    uint32_t end_pc;
    if (pc >= 0x8289ecu && pc < 0x8289efu)
        end_pc = 0x8289efu;
    else if (pc >= 0x8289efu && pc < 0x8289f6u)
        end_pc = 0x8289f6u;
    else if (pc >= 0x8289f6u && pc < 0x8289f9u)
        end_pc = 0x8289f9u;
    else if (pc >= 0x8289f9u && pc < 0x8289fau)
        end_pc = 0x8289fau;
    else
        return 0;
    bool width_neutral = false;
    bool byte_accumulator = false;
    switch (pc) {
    case 0x8289ecu: byte_accumulator = true; break;
    case 0x8289efu: byte_accumulator = true; break;
    case 0x8289f1u: byte_accumulator = true; break;
    case 0x8289f3u: byte_accumulator = true; break;
    case 0x8289f6u: byte_accumulator = true; break;
    case 0x8289f9u: width_neutral = true; break;
    default: break;
    }
    if (!MenuCursorReady(registers, cpu, step_budget, false, byte_accumulator,
            width_neutral, pc, end_pc))
        return 0;
    const Cart *cart = MenuCursorRom(registers, pc, opcode, 0x8289ecu,
        "\x20\xc4\x89\xa9\x01\xa6\x58\xac\xa9\x14\x20\xfa\x89\x60", 14u);
    if (!cart)
        return 0;
    const unsigned direct_penalty = (registers->dp & 0xffu) != 0u;
    NativeSpanState span = {BufferSpanCycleBudget(cpu, *deadline), step_budget, 0, 0, 0, 0};
    switch (pc) {
    case 0x8289ecu: goto call_8289c4;
    case 0x8289efu: goto set_accumulator;
    case 0x8289f1u: goto load_x_first_word;
    case 0x8289f3u: goto load_y_cursor_slot;
    case 0x8289f6u: goto call_8289fa;
    case 0x8289f9u: goto return_caller;
    default: return 0;
    }
call_8289c4: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x8289ecu);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x8289ecu, 0x20u, 0x8289c4u, false, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
set_accumulator: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289efu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0001u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x89f1u);
}
load_x_first_word: {
    const uint32_t address = (uint16_t)(registers->dp + 0x58u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 4u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address) ||
        !Lufia2DecompIsDecompressSourceByte(cart, high))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289f1u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, Lufia2DecompReadData(registers, address, high, true), false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x89f3u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
load_y_cursor_slot: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14a9u) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    if (!NativeSpanStepAllowed(&span, cpu, 5u, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address) ||
        !Lufia2DecompIsDecompressSourceByte(cart, high))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289f3u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa0u, Lufia2DecompReadData(registers, address, high, true), false);
    NativeSpanStep(&span, registers, cpu, 5u, 0x89f6u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
call_8289fa: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x8289f6u);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x8289f6u, 0x20u, 0x8289fau, false, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
return_caller: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f00u || registers->sp > 0x1ffdu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x8289f9u);
    const int cycles = Lufia2DecompRunReturn(registers, 0x8289f9u, 0x60u, false, registers->mf, true);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
finished:
    return CompleteMenuCursorSpan(&span, step_count);
}

int Lufia2DecompRunMenuCursorParentSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
                                               uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
                                               unsigned step_budget, long *step_count, const uint64_t *deadline) {
    if (pc >= 0x828704u && pc <= 0x82871fu)
        return Lufia2DecompRunMenuPresentDisplaySpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                                                     step_budget, step_count, deadline);
    if (pc >= 0x828720u && pc <= 0x82889bu)
        return Lufia2DecompRunMenuCursorInputSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                                                  step_budget, step_count, deadline);
    if (pc >= 0x82898du && pc <= 0x8289a3u)
        return Lufia2DecompRunMenuValidateCursorSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                                                     step_budget, step_count, deadline);
    if (pc >= 0x8289a4u && pc <= 0x8289bbu)
        return Lufia2DecompRunMenuAuxiliarySpritesSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                                                       step_budget, step_count, deadline);
    if (pc >= 0x8289bcu && pc <= 0x8289c3u)
        return Lufia2DecompRunMenuReplaceCursorSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                                                    step_budget, step_count, deadline);
    if (pc >= 0x8289c4u && pc <= 0x8289ebu)
        return Lufia2DecompRunMenuCursorPairSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                                                 step_budget, step_count, deadline);
    if (pc >= 0x8289ecu && pc <= 0x8289f9u)
        return Lufia2DecompRunMenuMoveCursorPairSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                                                     step_budget, step_count, deadline);
    if (pc >= 0x8289fau && pc <= 0x828aa5u)
        return Lufia2DecompRunMenuCursorSlideStartSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                                                       step_budget, step_count, deadline);
    return 0;
}

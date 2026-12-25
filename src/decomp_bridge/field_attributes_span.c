#include "field_graphics_spans.h"

#include "field_attribute_spans.h"
#include "rom_code_guard.h"

#if defined(_MSC_VER)
__declspec(noinline)
#elif defined(__GNUC__)
__attribute__((noinline))
#endif
static int Lufia2DecompRunFieldListedAttributesSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
                                                    uint8_t opcode, uint64_t dynamic_epoch,
                                                    uint64_t write_epoch, unsigned step_budget,
                                                    long *step_count, const uint64_t *deadline) {
    uint32_t end_pc;
    if (pc >= 0x80eeebu && pc < 0x80ef2eu)
        end_pc = 0x80ef2eu;
    else if (pc >= 0x80ef2eu && pc < 0x80ef2fu)
        end_pc = 0x80ef2fu;
    else
        return 0;
    bool width_neutral = false;
    bool byte_accumulator = false;
    switch (pc) {
    case 0x80eeebu: byte_accumulator = true; break;
    case 0x80eeedu: byte_accumulator = true; break;
    case 0x80eeeeu: byte_accumulator = true; break;
    case 0x80eeefu: width_neutral = true; break;
    case 0x80eef6u: width_neutral = true; break;
    case 0x80eef8u: byte_accumulator = true; break;
    case 0x80eefcu: byte_accumulator = true; break;
    case 0x80eefeu: byte_accumulator = true; break;
    case 0x80ef00u: byte_accumulator = true; break;
    case 0x80ef04u: byte_accumulator = true; break;
    case 0x80ef08u: byte_accumulator = true; break;
    case 0x80ef0bu: byte_accumulator = true; break;
    case 0x80ef0fu: byte_accumulator = true; break;
    case 0x80ef10u: byte_accumulator = true; break;
    case 0x80ef14u: width_neutral = true; break;
    case 0x80ef22u: width_neutral = true; break;
    case 0x80ef24u: byte_accumulator = true; break;
    case 0x80ef27u: byte_accumulator = true; break;
    case 0x80ef29u: byte_accumulator = true; break;
    case 0x80ef2cu: byte_accumulator = true; break;
    case 0x80ef2eu: width_neutral = true; break;
    default: break;
    }
    if (!NativeSpanReady(registers, cpu, step_budget, false, byte_accumulator,
            width_neutral, pc, end_pc))
        return 0;
    const Cart *cart = NativeSpanRom(registers, pc, opcode, 0x80eeebu,
        "\xa9\x7e\x48\xab\xc2\x20\xbf\x00\xf0\x7e\xaa\xe2\x20\xbf\x00\xf0\x7e\xc9\xff\xf0\x2e\xbf\x02"
        "\xf0\x7e\x8f\x02\x42\x00\xad\xb9\x05\x8f\x03\x42\x00\x7b\xbf\x01\xf0\x7e\xc2\x20\x18\x6f\x16"
        "\x42\x00\xa8\x8a\x18\x69\x03\x00\xaa\xe2\x20\xb9\x00\x40\x09\x04\x99\x00\x40\x80\xca\x60", 68u);
    if (!cart)
        return 0;
    NativeSpanState span = {BufferSpanCycleBudget(cpu, *deadline), step_budget, 0, 0, 0, 0};
    switch (pc) {
    case 0x80eeebu: goto listed_wram_bank;
    case 0x80eeedu: goto save_listed_bank;
    case 0x80eeeeu: goto set_listed_bank;
    case 0x80eeefu: goto widen_list_pointer;
    case 0x80eef1u: goto read_list_pointer;
    case 0x80eef5u: goto select_list_pointer;
    case 0x80eef6u: goto narrow_list_record;
    case 0x80eef8u: goto read_list_marker;
    case 0x80eefcu: goto test_list_end;
    case 0x80eefeu: goto finish_list;
    case 0x80ef00u: goto read_list_row;
    case 0x80ef04u: goto multiply_list_row;
    case 0x80ef08u: goto read_list_width;
    case 0x80ef0bu: goto multiply_list_width;
    case 0x80ef0fu: goto clear_list_column_high;
    case 0x80ef10u: goto read_list_column;
    case 0x80ef14u: goto widen_list_cell;
    case 0x80ef16u: goto clear_list_carry;
    case 0x80ef17u: goto add_list_row_product;
    case 0x80ef1bu: goto select_list_cell;
    case 0x80ef1cu: goto list_record_position;
    case 0x80ef1du: goto clear_list_stride_carry;
    case 0x80ef1eu: goto next_list_record;
    case 0x80ef21u: goto select_next_list_record;
    case 0x80ef22u: goto narrow_list_attribute;
    case 0x80ef24u: goto read_list_attribute;
    case 0x80ef27u: goto listed_attribute_bit;
    case 0x80ef29u: goto store_list_attribute;
    case 0x80ef2cu: goto repeat_list_records;
    case 0x80ef2eu: goto return_listed_cells;
    default: return 0;
    }
listed_wram_bank: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80eeebu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x007eu, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xeeedu);
}
save_listed_bank: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline) || registers->sp < 0x1f01u || registers->sp > 0x1fffu)
        goto finished;
    Lufia2SpanFetch(registers, 0x80eeedu, 1u, span.instructions != 0u);
    const uint16_t value = registers->a;
    registers->write(registers->mem, registers->sp--, (uint8_t)value);
    NativeSpanStep(&span, registers, cpu, 3u, 0xeeeeu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
set_listed_bank: {
    if (!NativeSpanStepAllowed(&span, cpu, 4u, *deadline) || registers->sp < 0x1f00u || registers->sp > 0x1ffeu)
        goto finished;
    Lufia2SpanFetch(registers, 0x80eeeeu, 1u, span.instructions != 0u);
    uint16_t value = registers->read(registers->mem, ++registers->sp);
    registers->db = (uint8_t)value;
    registers->z = value == 0u;
    registers->n = (value & 0x80u) != 0u;
    NativeSpanStep(&span, registers, cpu, 4u, 0xeeefu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
widen_list_pointer: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80eeefu, 2u, span.instructions != 0u);
    interp816_setFlags(registers, interp816_getFlags(registers) & ~0x20u);
    NativeSpanStep(&span, registers, cpu, 3u, 0xeef1u);
}
read_list_pointer: {
    const uint32_t address = (0x7ef000u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 6u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address) ||
        !Lufia2DecompIsDecompressSourceByte(cart, high))
        goto finished;
    Lufia2SpanFetch(registers, 0x80eef1u, 4u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, true), false);
    NativeSpanStep(&span, registers, cpu, cycles, 0xeef5u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
select_list_pointer: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80eef5u, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, registers->a, false);
    NativeSpanStep(&span, registers, cpu, 2u, 0xeef6u);
}
narrow_list_record: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80eef6u, 2u, span.instructions != 0u);
    interp816_setFlags(registers, interp816_getFlags(registers) | 0x20u);
    NativeSpanStep(&span, registers, cpu, 3u, 0xeef8u);
}
read_list_marker: {
    const uint32_t address = (0x7ef000u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 5u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x80eef8u, 4u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0xeefcu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
test_list_end: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80eefcu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xc9u, 0x00ffu, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xeefeu);
}
finish_list: {
    const bool taken = registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80eefeu, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0xef2eu : 0xef00u);
    if (taken)
        goto finished;
}
read_list_row: {
    const uint32_t address = (0x7ef002u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 5u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef00u, 4u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0xef04u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
multiply_list_row: {
    const uint32_t address = 0x004202u;
    const uint32_t high = (address + 1u) & 0xffffffu;
    if (!NativeSpanStepAllowed(&span, cpu, 5u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef04u, 4u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, 5u, 0xef08u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
read_list_width: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x05b9u) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef08u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0xef0bu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
multiply_list_width: {
    const uint32_t address = 0x004203u;
    const uint32_t high = (address + 1u) & 0xffffffu;
    if (!NativeSpanStepAllowed(&span, cpu, 5u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef0bu, 4u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, 5u, 0xef0fu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
clear_list_column_high: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef0fu, 1u, span.instructions != 0u);
    registers->a = registers->dp;
    registers->z = registers->a == 0u;
    registers->n = (registers->a & 0x8000u) != 0u;
    NativeSpanStep(&span, registers, cpu, 2u, 0xef10u);
}
read_list_column: {
    const uint32_t address = (0x7ef001u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 5u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef10u, 4u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0xef14u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
widen_list_cell: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef14u, 2u, span.instructions != 0u);
    interp816_setFlags(registers, interp816_getFlags(registers) & ~0x20u);
    NativeSpanStep(&span, registers, cpu, 3u, 0xef16u);
}
clear_list_carry: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef16u, 1u, span.instructions != 0u);
    registers->c = false;
    NativeSpanStep(&span, registers, cpu, 2u, 0xef17u);
}
add_list_row_product: {
    const uint32_t address = 0x004216u;
    const uint32_t high = (address + 1u) & 0xffffffu;
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef17u, 4u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x69u, Lufia2DecompReadData(registers, address, high, true), false);
    NativeSpanStep(&span, registers, cpu, 6u, 0xef1bu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
select_list_cell: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef1bu, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa0u, registers->a, false);
    NativeSpanStep(&span, registers, cpu, 2u, 0xef1cu);
}
list_record_position: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef1cu, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, registers->x, false);
    NativeSpanStep(&span, registers, cpu, 2u, 0xef1du);
}
clear_list_stride_carry: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef1du, 1u, span.instructions != 0u);
    registers->c = false;
    NativeSpanStep(&span, registers, cpu, 2u, 0xef1eu);
}
next_list_record: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef1eu, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x69u, 0x0003u, false);
    NativeSpanStep(&span, registers, cpu, 3u, 0xef21u);
}
select_next_list_record: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef21u, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, registers->a, false);
    NativeSpanStep(&span, registers, cpu, 2u, 0xef22u);
}
narrow_list_attribute: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef22u, 2u, span.instructions != 0u);
    interp816_setFlags(registers, interp816_getFlags(registers) | 0x20u);
    NativeSpanStep(&span, registers, cpu, 3u, 0xef24u);
}
read_list_attribute: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x4000u + registers->y) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x4000u >> 8) != ((0x4000u + registers->y) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef24u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0xef27u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
listed_attribute_bit: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef27u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x09u, 0x0004u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xef29u);
}
store_list_attribute: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x4000u + registers->y) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 5u + 1u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef29u, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0xef2cu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
repeat_list_records: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef2cu, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, 3u, 0xeef8u);
    goto finished;
}
return_listed_cells: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f00u || registers->sp > 0x1ffdu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x80ef2eu);
    const int cycles = Lufia2DecompRunReturn(registers, 0x80ef2eu, 0x60u, false, registers->mf, true);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
finished:
    return CompleteNativeSpan(&span, step_count);
}

#if defined(_MSC_VER)
__declspec(noinline)
#elif defined(__GNUC__)
__attribute__((noinline))
#endif
static int Lufia2DecompRunFieldActorOccupancySpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
                                                  uint8_t opcode, uint64_t dynamic_epoch,
                                                  uint64_t write_epoch, unsigned step_budget,
                                                  long *step_count, const uint64_t *deadline) {
    uint32_t end_pc;
    if (pc >= 0x80ef2fu && pc < 0x80ef34u)
        end_pc = 0x80ef34u;
    else if (pc >= 0x80ef3bu && pc < 0x80ef8au)
        end_pc = 0x80ef8au;
    else if (pc >= 0x80ef8du && pc < 0x80ef8eu)
        end_pc = 0x80ef8eu;
    else
        return 0;
    bool width_neutral = false;
    bool byte_accumulator = false;
    switch (pc) {
    case 0x80ef2fu: byte_accumulator = true; break;
    case 0x80ef30u: byte_accumulator = true; break;
    case 0x80ef31u: byte_accumulator = true; break;
    case 0x80ef3bu: byte_accumulator = true; break;
    case 0x80ef3eu: byte_accumulator = true; break;
    case 0x80ef41u: byte_accumulator = true; break;
    case 0x80ef44u: byte_accumulator = true; break;
    case 0x80ef47u: byte_accumulator = true; break;
    case 0x80ef48u: byte_accumulator = true; break;
    case 0x80ef4au: byte_accumulator = true; break;
    case 0x80ef4eu: byte_accumulator = true; break;
    case 0x80ef50u: byte_accumulator = true; break;
    case 0x80ef52u: byte_accumulator = true; break;
    case 0x80ef55u: byte_accumulator = true; break;
    case 0x80ef57u: byte_accumulator = true; break;
    case 0x80ef59u: byte_accumulator = true; break;
    case 0x80ef5bu: byte_accumulator = true; break;
    case 0x80ef5du: byte_accumulator = true; break;
    case 0x80ef5fu: byte_accumulator = true; break;
    case 0x80ef61u: byte_accumulator = true; break;
    case 0x80ef63u: byte_accumulator = true; break;
    case 0x80ef65u: byte_accumulator = true; break;
    case 0x80ef66u: byte_accumulator = true; break;
    case 0x80ef69u: width_neutral = true; break;
    case 0x80ef70u: width_neutral = true; break;
    case 0x80ef72u: byte_accumulator = true; break;
    case 0x80ef76u: byte_accumulator = true; break;
    case 0x80ef78u: byte_accumulator = true; break;
    case 0x80ef7cu: byte_accumulator = true; break;
    case 0x80ef7eu: byte_accumulator = true; break;
    case 0x80ef80u: byte_accumulator = true; break;
    case 0x80ef84u: byte_accumulator = true; break;
    case 0x80ef86u: byte_accumulator = true; break;
    case 0x80ef8du: width_neutral = true; break;
    default: break;
    }
    if (!NativeSpanReady(registers, cpu, step_budget, false, byte_accumulator,
            width_neutral, pc, end_pc))
        return 0;
    const Cart *cart = NativeSpanRom(registers, pc, opcode, 0x80ef2fu,
        "\x4b\xab\xa0\x27\x00\xb9\x22\x06\x89\x06\xd0\x4f\xb9\xe2\x06\x8d\x02\x42\xad\xb9\x05\x8d\x03\x42"
        "\xbb\x64\x9a\xbf\x16\xe2\x7f\xc9\x02\x90\x13\xbd\xd2\x05\xc9\x71\xf0\x0c\xc9\x72\xf0\x08\xc9\x73"
        "\xf0\x04\xa9\xff\x85\x9a\x7b\xb9\xba\x06\xc2\x20\x18\x6d\x16\x42\xaa\xe2\x20\xbf\x00\x40\x7e\x09"
        "\x01\x9f\x00\x40\x7e\xa5\x9a\xf0\x0a\xbf\x01\x40\x7e\x09\x01\x9f\x01\x40\x7e\x88\x10\xa7\x6b", 95u);
    if (!cart)
        return 0;
    const unsigned direct_penalty = (registers->dp & 0xffu) != 0u;
    NativeSpanState span = {BufferSpanCycleBudget(cpu, *deadline), step_budget, 0, 0, 0, 0};
    switch (pc) {
    case 0x80ef2fu: goto save_code_bank;
    case 0x80ef30u: goto set_actor_bank;
    case 0x80ef31u: goto last_actor;
    case 0x80ef3bu: goto read_actor_row;
    case 0x80ef3eu: goto multiply_actor_row;
    case 0x80ef41u: goto read_actor_width;
    case 0x80ef44u: goto multiply_actor_width;
    case 0x80ef47u: goto select_actor_record;
    case 0x80ef48u: goto clear_wide_actor;
    case 0x80ef4au: goto read_actor_extent;
    case 0x80ef4eu: goto test_actor_extent;
    case 0x80ef50u: goto skip_narrow_actor;
    case 0x80ef52u: goto read_actor_kind;
    case 0x80ef55u: goto test_actor_kind_first;
    case 0x80ef57u: goto select_narrow_first;
    case 0x80ef59u: goto test_actor_kind_second;
    case 0x80ef5bu: goto select_narrow_second;
    case 0x80ef5du: goto test_actor_kind_third;
    case 0x80ef5fu: goto select_narrow_third;
    case 0x80ef61u: goto wide_actor_marker;
    case 0x80ef63u: goto store_wide_actor;
    case 0x80ef65u: goto clear_actor_column_high;
    case 0x80ef66u: goto read_actor_column;
    case 0x80ef69u: goto widen_actor_cell;
    case 0x80ef6bu: goto clear_actor_carry;
    case 0x80ef6cu: goto add_actor_product;
    case 0x80ef6fu: goto select_actor_cell;
    case 0x80ef70u: goto narrow_actor_attribute;
    case 0x80ef72u: goto read_actor_attribute;
    case 0x80ef76u: goto occupancy_bit;
    case 0x80ef78u: goto store_actor_attribute;
    case 0x80ef7cu: goto read_wide_actor;
    case 0x80ef7eu: goto skip_second_cell;
    case 0x80ef80u: goto read_second_attribute;
    case 0x80ef84u: goto second_occupancy_bit;
    case 0x80ef86u: goto store_second_attribute;
    case 0x80ef8du: goto return_actor_cells;
    default: return 0;
    }
save_code_bank: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline) || registers->sp < 0x1f01u || registers->sp > 0x1fffu)
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef2fu, 1u, span.instructions != 0u);
    const uint16_t value = registers->k;
    registers->write(registers->mem, registers->sp--, (uint8_t)value);
    NativeSpanStep(&span, registers, cpu, 3u, 0xef30u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
set_actor_bank: {
    if (!NativeSpanStepAllowed(&span, cpu, 4u, *deadline) || registers->sp < 0x1f00u || registers->sp > 0x1ffeu)
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef30u, 1u, span.instructions != 0u);
    uint16_t value = registers->read(registers->mem, ++registers->sp);
    registers->db = (uint8_t)value;
    registers->z = value == 0u;
    registers->n = (value & 0x80u) != 0u;
    NativeSpanStep(&span, registers, cpu, 4u, 0xef31u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
last_actor: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef31u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa0u, 0x0027u, false);
    NativeSpanStep(&span, registers, cpu, 3u, 0xef34u);
    goto finished;
}
read_actor_row: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x06e2u + registers->y) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x06e2u >> 8) != ((0x06e2u + registers->y) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef3bu, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0xef3eu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
multiply_actor_row: {
    const uint32_t address = ((uint32_t)registers->db << 16) | 0x4202u;
    const bool mapped_math = (registers->db & 0x7fu) < 0x40u;
    if (!NativeSpanStepAllowed(&span, cpu, 4u, *deadline) || (!mapped_math && !Lufia2DecompIsWramByte(address)))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef3eu, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, address + 1u, registers->a, false);
    NativeSpanStep(&span, registers, cpu, 4u, 0xef41u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
read_actor_width: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x05b9u) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef41u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0xef44u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
multiply_actor_width: {
    const uint32_t address = ((uint32_t)registers->db << 16) | 0x4203u;
    const bool mapped_math = (registers->db & 0x7fu) < 0x40u;
    if (!NativeSpanStepAllowed(&span, cpu, 4u, *deadline) || (!mapped_math && !Lufia2DecompIsWramByte(address)))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef44u, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, address + 1u, registers->a, false);
    NativeSpanStep(&span, registers, cpu, 4u, 0xef47u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
select_actor_record: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef47u, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, registers->y, false);
    NativeSpanStep(&span, registers, cpu, 2u, 0xef48u);
}
clear_wide_actor: {
    const uint32_t address = (uint16_t)(registers->dp + 0x9au);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef48u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, 0u, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0xef4au);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
read_actor_extent: {
    const uint32_t address = (0x7fe216u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 5u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef4au, 4u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0xef4eu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
test_actor_extent: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef4eu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xc9u, 0x0002u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xef50u);
}
skip_narrow_actor: {
    const bool taken = !registers->c;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef50u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0xef65u : 0xef52u);
    if (taken)
        goto clear_actor_column_high;
}
read_actor_kind: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x05d2u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x05d2u >> 8) != ((0x05d2u + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef52u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0xef55u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
test_actor_kind_first: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef55u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xc9u, 0x0071u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xef57u);
}
select_narrow_first: {
    const bool taken = registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef57u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0xef65u : 0xef59u);
    if (taken)
        goto clear_actor_column_high;
}
test_actor_kind_second: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef59u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xc9u, 0x0072u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xef5bu);
}
select_narrow_second: {
    const bool taken = registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef5bu, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0xef65u : 0xef5du);
    if (taken)
        goto clear_actor_column_high;
}
test_actor_kind_third: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef5du, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xc9u, 0x0073u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xef5fu);
}
select_narrow_third: {
    const bool taken = registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef5fu, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0xef65u : 0xef61u);
    if (taken)
        goto clear_actor_column_high;
}
wide_actor_marker: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef61u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x00ffu, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xef63u);
}
store_wide_actor: {
    const uint32_t address = (uint16_t)(registers->dp + 0x9au);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef63u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0xef65u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
clear_actor_column_high: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef65u, 1u, span.instructions != 0u);
    registers->a = registers->dp;
    registers->z = registers->a == 0u;
    registers->n = (registers->a & 0x8000u) != 0u;
    NativeSpanStep(&span, registers, cpu, 2u, 0xef66u);
}
read_actor_column: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x06bau + registers->y) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x06bau >> 8) != ((0x06bau + registers->y) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef66u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0xef69u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
widen_actor_cell: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef69u, 2u, span.instructions != 0u);
    interp816_setFlags(registers, interp816_getFlags(registers) & ~0x20u);
    NativeSpanStep(&span, registers, cpu, 3u, 0xef6bu);
}
clear_actor_carry: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef6bu, 1u, span.instructions != 0u);
    registers->c = false;
    NativeSpanStep(&span, registers, cpu, 2u, 0xef6cu);
}
add_actor_product: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x4216u) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 5u;
    const bool mapped_math = (registers->db & 0x7fu) < 0x40u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) ||
        (!mapped_math && (!Lufia2DecompIsDecompressSourceByte(cart, address) ||
                          !Lufia2DecompIsDecompressSourceByte(cart, high))))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef6cu, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x69u, Lufia2DecompReadData(registers, address, high, true), false);
    NativeSpanStep(&span, registers, cpu, cycles, 0xef6fu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
select_actor_cell: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef6fu, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, registers->a, false);
    NativeSpanStep(&span, registers, cpu, 2u, 0xef70u);
}
narrow_actor_attribute: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef70u, 2u, span.instructions != 0u);
    interp816_setFlags(registers, interp816_getFlags(registers) | 0x20u);
    NativeSpanStep(&span, registers, cpu, 3u, 0xef72u);
}
read_actor_attribute: {
    const uint32_t address = (0x7e4000u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 5u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef72u, 4u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0xef76u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
occupancy_bit: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef76u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x09u, 0x0001u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xef78u);
}
store_actor_attribute: {
    const uint32_t address = (0x7e4000u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 5u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef78u, 4u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0xef7cu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
read_wide_actor: {
    const uint32_t address = (uint16_t)(registers->dp + 0x9au);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef7cu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0xef7eu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
skip_second_cell: {
    const bool taken = registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef7eu, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0xef8au : 0xef80u);
    if (taken)
        goto finished;
}
read_second_attribute: {
    const uint32_t address = (0x7e4001u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 5u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef80u, 4u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0xef84u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
second_occupancy_bit: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef84u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x09u, 0x0001u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xef86u);
}
store_second_attribute: {
    const uint32_t address = (0x7e4001u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 5u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x80ef86u, 4u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0xef8au);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
return_actor_cells: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f00u || registers->sp > 0x1ffcu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x80ef8du);
    const int cycles = Lufia2DecompRunReturn(registers, 0x80ef8du, 0x6bu, true, registers->mf, true);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
finished:
    return CompleteNativeSpan(&span, step_count);
}

static int Lufia2DecompRunFieldAttributeFrameSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
                                                  uint8_t opcode, uint64_t dynamic_epoch,
                                                  uint64_t write_epoch, unsigned step_budget,
                                                  long *step_count, const uint64_t *deadline) {
    uint32_t start_pc, end_pc;
    if (pc >= 0x80ed9cu && pc < 0x80eda5u) {
        start_pc = 0x80ed9cu;
        end_pc = 0x80eda5u;
    } else if (pc >= 0x80eee5u && pc < 0x80eeebu) {
        start_pc = 0x80eee5u;
        end_pc = 0x80eeebu;
    } else
        return 0;
    if (!cpu || !cpu->ram || !g_snes || cpu->ram != g_snes->ram || registers->e || !step_budget ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        (pc + 1u < end_pc && !Lufia2DecompFrameRangeQuiet(pc + 1u, end_pc)))
        return 0;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 1u, &offset);
    const unsigned delta = pc - start_pc;
    if (!cart || offset < delta)
        return 0;
    const unsigned first = offset - delta;
    if (start_pc == 0x80ed9cu &&
        (cart->romSize < first + 9u || Lufia2CodeDiffers(cart, first, "\x48\xda\x5a\x8b\x08\xe2\x20\xc2\x10", 9u)))
        return 0;
    else if (start_pc == 0x80eee5u &&
             (cart->romSize < first + 6u || Lufia2CodeDiffers(cart, first, "\x28\xab\x7a\xfa\x68\x6b", 6u)))
        return 0;
    NativeSpanState span = {BufferSpanCycleBudget(cpu, *deadline), step_budget, 0, 0, 0, 0};
    switch (pc) {
    case 0x80ed9cu: goto save_map_id;
    case 0x80ed9du: goto save_caller_x;
    case 0x80ed9eu: goto save_caller_y;
    case 0x80ed9fu: goto save_caller_bank;
    case 0x80eda0u: goto save_caller_flags;
    case 0x80eda1u: goto narrow_map_id;
    case 0x80eda3u: goto widen_map_indices;
    case 0x80eee5u: goto restore_caller_flags;
    case 0x80eee6u: goto restore_caller_bank;
    case 0x80eee7u: goto restore_caller_y;
    case 0x80eee8u: goto restore_caller_x;
    case 0x80eee9u: goto restore_map_id;
    case 0x80eeeau: goto return_attributes;
    default: return 0;
    }
save_map_id: {
    const bool byte = registers->mf;
    const unsigned cycles = byte ? 3u : 4u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || registers->sp < (byte ? 0x1f01u : 0x1f02u) ||
        registers->sp > 0x1fffu)
        goto finished;
    Lufia2SpanFetch(registers, 0x80ed9cu, 1u, span.instructions != 0u);
    const uint16_t value = registers->a;
    if (!byte)
        registers->write(registers->mem, registers->sp--, (uint8_t)(value >> 8));
    registers->write(registers->mem, registers->sp--, (uint8_t)value);
    NativeSpanStep(&span, registers, cpu, cycles, 0xed9du);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
save_caller_x: {
    const bool byte = registers->xf;
    const unsigned cycles = byte ? 3u : 4u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || registers->sp < (byte ? 0x1f01u : 0x1f02u) ||
        registers->sp > 0x1fffu)
        goto finished;
    Lufia2SpanFetch(registers, 0x80ed9du, 1u, span.instructions != 0u);
    const uint16_t value = registers->x;
    if (!byte)
        registers->write(registers->mem, registers->sp--, (uint8_t)(value >> 8));
    registers->write(registers->mem, registers->sp--, (uint8_t)value);
    NativeSpanStep(&span, registers, cpu, cycles, 0xed9eu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
save_caller_y: {
    const bool byte = registers->xf;
    const unsigned cycles = byte ? 3u : 4u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || registers->sp < (byte ? 0x1f01u : 0x1f02u) ||
        registers->sp > 0x1fffu)
        goto finished;
    Lufia2SpanFetch(registers, 0x80ed9eu, 1u, span.instructions != 0u);
    const uint16_t value = registers->y;
    if (!byte)
        registers->write(registers->mem, registers->sp--, (uint8_t)(value >> 8));
    registers->write(registers->mem, registers->sp--, (uint8_t)value);
    NativeSpanStep(&span, registers, cpu, cycles, 0xed9fu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
save_caller_bank: {
    const bool byte = true;
    const unsigned cycles = byte ? 3u : 4u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || registers->sp < (byte ? 0x1f01u : 0x1f02u) ||
        registers->sp > 0x1fffu)
        goto finished;
    Lufia2SpanFetch(registers, 0x80ed9fu, 1u, span.instructions != 0u);
    const uint16_t value = registers->db;
    if (!byte)
        registers->write(registers->mem, registers->sp--, (uint8_t)(value >> 8));
    registers->write(registers->mem, registers->sp--, (uint8_t)value);
    NativeSpanStep(&span, registers, cpu, cycles, 0xeda0u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
save_caller_flags: {
    const bool byte = true;
    const unsigned cycles = byte ? 3u : 4u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || registers->sp < (byte ? 0x1f01u : 0x1f02u) ||
        registers->sp > 0x1fffu)
        goto finished;
    Lufia2SpanFetch(registers, 0x80eda0u, 1u, span.instructions != 0u);
    const uint16_t value = interp816_getFlags(registers);
    if (!byte)
        registers->write(registers->mem, registers->sp--, (uint8_t)(value >> 8));
    registers->write(registers->mem, registers->sp--, (uint8_t)value);
    NativeSpanStep(&span, registers, cpu, cycles, 0xeda1u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
narrow_map_id: {
    const unsigned cycles = 3u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80eda1u, 2u, span.instructions != 0u);
    interp816_setFlags(registers, interp816_getFlags(registers) | 0x20u);
    NativeSpanStep(&span, registers, cpu, cycles, 0xeda3u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
widen_map_indices: {
    const unsigned cycles = 3u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x80eda3u, 2u, span.instructions != 0u);
    interp816_setFlags(registers, interp816_getFlags(registers) & ~0x10u);
    NativeSpanStep(&span, registers, cpu, cycles, 0xeda5u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
restore_caller_flags: {
    const bool byte = true;
    const unsigned cycles = byte ? 4u : 5u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || registers->sp < 0x1f00u ||
        registers->sp > (byte ? 0x1ffeu : 0x1ffdu))
        goto finished;
    Lufia2SpanFetch(registers, 0x80eee5u, 1u, span.instructions != 0u);
    uint16_t value = registers->read(registers->mem, ++registers->sp);
    if (!byte)
        value |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
    interp816_setFlags(registers, (uint8_t)value);
    NativeSpanStep(&span, registers, cpu, cycles, 0xeee6u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
restore_caller_bank: {
    const bool byte = true;
    const unsigned cycles = byte ? 4u : 5u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || registers->sp < 0x1f00u ||
        registers->sp > (byte ? 0x1ffeu : 0x1ffdu))
        goto finished;
    Lufia2SpanFetch(registers, 0x80eee6u, 1u, span.instructions != 0u);
    uint16_t value = registers->read(registers->mem, ++registers->sp);
    if (!byte)
        value |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
    registers->db = (uint8_t)value;
    registers->z = value == 0u;
    registers->n = (value & 0x80u) != 0u;
    NativeSpanStep(&span, registers, cpu, cycles, 0xeee7u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
restore_caller_y: {
    const bool byte = registers->xf;
    const unsigned cycles = byte ? 4u : 5u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || registers->sp < 0x1f00u ||
        registers->sp > (byte ? 0x1ffeu : 0x1ffdu))
        goto finished;
    Lufia2SpanFetch(registers, 0x80eee7u, 1u, span.instructions != 0u);
    uint16_t value = registers->read(registers->mem, ++registers->sp);
    if (!byte)
        value |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
    Lufia2DecompApplyOperand(registers, 0xa0u, value, byte);
    NativeSpanStep(&span, registers, cpu, cycles, 0xeee8u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
restore_caller_x: {
    const bool byte = registers->xf;
    const unsigned cycles = byte ? 4u : 5u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || registers->sp < 0x1f00u ||
        registers->sp > (byte ? 0x1ffeu : 0x1ffdu))
        goto finished;
    Lufia2SpanFetch(registers, 0x80eee8u, 1u, span.instructions != 0u);
    uint16_t value = registers->read(registers->mem, ++registers->sp);
    if (!byte)
        value |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
    Lufia2DecompApplyOperand(registers, 0xa2u, value, byte);
    NativeSpanStep(&span, registers, cpu, cycles, 0xeee9u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
restore_map_id: {
    const bool byte = registers->mf;
    const unsigned cycles = byte ? 4u : 5u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || registers->sp < 0x1f00u ||
        registers->sp > (byte ? 0x1ffeu : 0x1ffdu))
        goto finished;
    Lufia2SpanFetch(registers, 0x80eee9u, 1u, span.instructions != 0u);
    uint16_t value = registers->read(registers->mem, ++registers->sp);
    if (!byte)
        value |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
    Lufia2DecompApplyOperand(registers, 0xa9u, value, byte);
    NativeSpanStep(&span, registers, cpu, cycles, 0xeeeau);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
return_attributes: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline))
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x80eeeau);
    const int cycles = Lufia2DecompRunReturn(registers, 0x80eeeau, 0x6bu, true, registers->mf, true);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
finished:
    return CompleteNativeSpan(&span, step_count);
}

int Lufia2DecompRunFieldAttributesSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned step_budget, long *step_count, const uint64_t *deadline) {
    if ((pc >= 0x80ed9cu && pc < 0x80eda5u) || (pc >= 0x80eee5u && pc < 0x80eeebu))
        return Lufia2DecompRunFieldAttributeFrameSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
            step_budget, step_count, deadline);
    if (pc >= 0x80eda5u && pc < 0x80eee5u)
        return Lufia2DecompRunFieldBuildAttributesSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
            step_budget, step_count, deadline);
    if (pc >= 0x80eeebu && pc < 0x80ef2fu)
        return Lufia2DecompRunFieldListedAttributesSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
            step_budget, step_count, deadline);
    if (pc >= 0x80ef2fu && pc < 0x80ef8eu)
        return Lufia2DecompRunFieldActorOccupancySpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
            step_budget, step_count, deadline);
    return 0;
}

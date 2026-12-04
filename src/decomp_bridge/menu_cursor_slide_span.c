#include "menu_cursor_span_support.h"

#if defined(_MSC_VER)
__declspec(noinline)
#elif defined(__GNUC__)
__attribute__((noinline))
#endif
int Lufia2DecompRunMenuCursorSlideStartSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
                                                   uint8_t opcode, uint64_t dynamic_epoch,
                                                   uint64_t write_epoch, unsigned step_budget,
                                                   long *step_count, const uint64_t *deadline) {
    uint32_t end_pc;
    if (pc >= 0x8289fau && pc < 0x828a75u)
        end_pc = 0x828a75u;
    else if (pc >= 0x828a9du && pc < 0x828aa6u)
        end_pc = 0x828aa6u;
    else
        return 0;
    bool width_neutral = false;
    bool byte_accumulator = false;
    switch (pc) {
    case 0x8289fau: byte_accumulator = true; break;
    case 0x8289fcu: byte_accumulator = true; break;
    case 0x8289feu: byte_accumulator = true; break;
    case 0x828a00u: byte_accumulator = true; break;
    case 0x828a02u: byte_accumulator = true; break;
    case 0x828a05u: byte_accumulator = true; break;
    case 0x828a07u: byte_accumulator = true; break;
    case 0x828a0au: byte_accumulator = true; break;
    case 0x828a0cu: byte_accumulator = true; break;
    case 0x828a0fu: byte_accumulator = true; break;
    case 0x828a11u: byte_accumulator = true; break;
    case 0x828a14u: byte_accumulator = true; break;
    case 0x828a16u: byte_accumulator = true; break;
    case 0x828a18u: byte_accumulator = true; break;
    case 0x828a1au: byte_accumulator = true; break;
    case 0x828a1du: byte_accumulator = true; break;
    case 0x828a1fu: byte_accumulator = true; break;
    case 0x828a22u: byte_accumulator = true; break;
    case 0x828a24u: byte_accumulator = true; break;
    case 0x828a26u: byte_accumulator = true; break;
    case 0x828a28u: byte_accumulator = true; break;
    case 0x828a2au: byte_accumulator = true; break;
    case 0x828a2cu: byte_accumulator = true; break;
    case 0x828a2eu: byte_accumulator = true; break;
    case 0x828a2fu: byte_accumulator = true; break;
    case 0x828a31u: byte_accumulator = true; break;
    case 0x828a33u: byte_accumulator = true; break;
    case 0x828a35u: byte_accumulator = true; break;
    case 0x828a37u: byte_accumulator = true; break;
    case 0x828a39u: byte_accumulator = true; break;
    case 0x828a3bu: byte_accumulator = true; break;
    case 0x828a3cu: byte_accumulator = true; break;
    case 0x828a3eu: byte_accumulator = true; break;
    case 0x828a40u: byte_accumulator = true; break;
    case 0x828a42u: byte_accumulator = true; break;
    case 0x828a44u: byte_accumulator = true; break;
    case 0x828a46u: byte_accumulator = true; break;
    case 0x828a48u: byte_accumulator = true; break;
    case 0x828a4au: byte_accumulator = true; break;
    case 0x828a4cu: byte_accumulator = true; break;
    case 0x828a4du: byte_accumulator = true; break;
    case 0x828a4fu: byte_accumulator = true; break;
    case 0x828a51u: byte_accumulator = true; break;
    case 0x828a53u: byte_accumulator = true; break;
    case 0x828a55u: byte_accumulator = true; break;
    case 0x828a57u: byte_accumulator = true; break;
    case 0x828a59u: byte_accumulator = true; break;
    case 0x828a5au: byte_accumulator = true; break;
    case 0x828a5cu: byte_accumulator = true; break;
    case 0x828a5eu: byte_accumulator = true; break;
    case 0x828a60u: byte_accumulator = true; break;
    case 0x828a62u: byte_accumulator = true; break;
    case 0x828a64u: byte_accumulator = true; break;
    case 0x828a66u: byte_accumulator = true; break;
    case 0x828a68u: byte_accumulator = true; break;
    case 0x828a6au: byte_accumulator = true; break;
    case 0x828a6cu: byte_accumulator = true; break;
    case 0x828a6fu: byte_accumulator = true; break;
    case 0x828a70u: byte_accumulator = true; break;
    case 0x828a72u: byte_accumulator = true; break;
    case 0x828a9du: byte_accumulator = true; break;
    case 0x828aa0u: byte_accumulator = true; break;
    case 0x828aa1u: byte_accumulator = true; break;
    case 0x828aa3u: byte_accumulator = true; break;
    default: break;
    }
    if (!MenuCursorReady(registers, cpu, step_budget, false, byte_accumulator,
            width_neutral, pc, end_pc))
        return 0;
    const Cart *cart = MenuCursorRom(registers, pc, opcode, 0x8289fau,
        "\x86\x00\xc9\x00\xf0\x02\x84\x00\xb9\x88\x13\x85\xdf\xb9\xe8\x13\x85\xe0\xbd\x88\x13\x85\xe1"
        "\xbd\xe8\x13\x85\xe2\xa4\x00\xa5\xe1\x99\x88\x13\xa5\xe2\x99\xe8\x13\xa9\x10\x85\xed\xa5\xdf"
        "\xc5\xe1\x90\x0d\xa5\xdf\x38\xe5\xe1\x85\xe3\xa9\x01\x85\xe5\x80\x0b\xa5\xe1\x38\xe5\xdf\x85"
        "\xe3\xa9\xff\x85\xe5\xa5\xe0\xc5\xe2\x90\x0d\xa5\xe0\x38\xe5\xe2\x85\xe4\xa9\x01\x85\xe6\x80"
        "\x0b\xa5\xe2\x38\xe5\xe0\x85\xe4\xa9\xff\x85\xe6\xa6\xe3\x86\xe1\xa5\xe3\xc5\xe4\xb0\x31\xb9"
        "\xe8\x13\x38\xe5\xe6\x99\xe8\x13\xa5\xe4\x38\xe5\xe3\x85\xe4\xb0\x03\x20\xd8\x8a\xb9\xe8\x13"
        "\x18\x65\xe6\x99\xe8\x13\xc5\xe0\xd0\x0a\xb9\x88\x13\xc5\xdf\xd0\x03\x4c\x07\x8b\x20\xfa\x8a"
        "\x80\xd8\xb9\x88\x13\x38\xe5\xe5\x99\x88\x13", 172u);
    if (!cart)
        return 0;
    const unsigned direct_penalty = (registers->dp & 0xffu) != 0u;
    NativeSpanState span = {BufferSpanCycleBudget(cpu, *deadline), step_budget, 0, 0, 0, 0};
    switch (pc) {
    case 0x8289fau: goto store_x_slide_item;
    case 0x8289fcu: goto compare_accumulator;
    case 0x8289feu: goto branch_equal;
    case 0x828a00u: goto store_y_slide_item;
    case 0x828a02u: goto load_sprite_x;
    case 0x828a05u: goto store_start_x;
    case 0x828a07u: goto load_sprite_y;
    case 0x828a0au: goto store_start_y;
    case 0x828a0cu: goto load_sprite_x_2;
    case 0x828a0fu: goto store_target_x;
    case 0x828a11u: goto load_sprite_y_2;
    case 0x828a14u: goto store_target_y;
    case 0x828a16u: goto load_y_slide_item;
    case 0x828a18u: goto load_target_x;
    case 0x828a1au: goto store_sprite_x;
    case 0x828a1du: goto load_target_y;
    case 0x828a1fu: goto store_sprite_y;
    case 0x828a22u: goto set_accumulator;
    case 0x828a24u: goto store_slide_count;
    case 0x828a26u: goto load_start_x;
    case 0x828a28u: goto compare_target_x;
    case 0x828a2au: goto branch_no_carry;
    case 0x828a2cu: goto load_start_x_2;
    case 0x828a2eu: goto set_carry;
    case 0x828a2fu: goto subtract_target_x;
    case 0x828a31u: goto store_distance_x;
    case 0x828a33u: goto set_accumulator_2;
    case 0x828a35u: goto store_step_x;
    case 0x828a37u: goto skip_ahead;
    case 0x828a39u: goto load_target_x_2;
    case 0x828a3bu: goto set_carry_2;
    case 0x828a3cu: goto subtract_start_x;
    case 0x828a3eu: goto store_distance_x_2;
    case 0x828a40u: goto set_accumulator_3;
    case 0x828a42u: goto store_step_x_2;
    case 0x828a44u: goto load_start_y;
    case 0x828a46u: goto compare_target_y;
    case 0x828a48u: goto branch_no_carry_2;
    case 0x828a4au: goto load_start_y_2;
    case 0x828a4cu: goto set_carry_3;
    case 0x828a4du: goto subtract_target_y;
    case 0x828a4fu: goto store_distance_y;
    case 0x828a51u: goto set_accumulator_4;
    case 0x828a53u: goto store_step_y;
    case 0x828a55u: goto skip_ahead_2;
    case 0x828a57u: goto load_target_y_2;
    case 0x828a59u: goto set_carry_4;
    case 0x828a5au: goto subtract_start_y;
    case 0x828a5cu: goto store_distance_y_2;
    case 0x828a5eu: goto set_accumulator_5;
    case 0x828a60u: goto store_step_y_2;
    case 0x828a62u: goto load_x_distance_x;
    case 0x828a64u: goto store_x_target_x;
    case 0x828a66u: goto load_distance_x;
    case 0x828a68u: goto compare_distance_y;
    case 0x828a6au: goto branch_carry;
    case 0x828a6cu: goto load_sprite_y_3;
    case 0x828a6fu: goto set_carry_5;
    case 0x828a70u: goto subtract_step_y;
    case 0x828a72u: goto store_sprite_y_2;
    case 0x828a9du: goto load_sprite_x_3;
    case 0x828aa0u: goto set_carry_6;
    case 0x828aa1u: goto subtract_step_x;
    case 0x828aa3u: goto store_sprite_x_2;
    default: return 0;
    }
store_x_slide_item: {
    const uint32_t address = (uint16_t)(registers->dp + 0x00u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 4u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address) ||
        !Lufia2DecompIsWramByte(high))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289fau, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->x, true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x89fcu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
compare_accumulator: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289fcu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xc9u, 0x0000u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x89feu);
}
branch_equal: {
    const bool taken = registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8289feu, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x8a02u : 0x8a00u);
    if (taken)
        goto load_sprite_x;
}
store_y_slide_item: {
    const uint32_t address = (uint16_t)(registers->dp + 0x00u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 4u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address) ||
        !Lufia2DecompIsWramByte(high))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a00u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->y, true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a02u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
load_sprite_x: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x1388u + registers->y) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x1388u >> 8) != ((0x1388u + registers->y) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a02u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a05u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
store_start_x: {
    const uint32_t address = (uint16_t)(registers->dp + 0xdfu);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a05u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a07u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
load_sprite_y: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x13e8u + registers->y) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x13e8u >> 8) != ((0x13e8u + registers->y) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a07u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a0au);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
store_start_y: {
    const uint32_t address = (uint16_t)(registers->dp + 0xe0u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a0au, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a0cu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
load_sprite_x_2: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x1388u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x1388u >> 8) != ((0x1388u + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a0cu, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a0fu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
store_target_x: {
    const uint32_t address = (uint16_t)(registers->dp + 0xe1u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a0fu, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a11u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
load_sprite_y_2: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x13e8u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x13e8u >> 8) != ((0x13e8u + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a11u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a14u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
store_target_y: {
    const uint32_t address = (uint16_t)(registers->dp + 0xe2u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a14u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a16u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
load_y_slide_item: {
    const uint32_t address = (uint16_t)(registers->dp + 0x00u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 4u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address) ||
        !Lufia2DecompIsDecompressSourceByte(cart, high))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a16u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa0u, Lufia2DecompReadData(registers, address, high, true), false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a18u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
load_target_x: {
    const uint32_t address = (uint16_t)(registers->dp + 0xe1u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a18u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a1au);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
store_sprite_x: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x1388u + registers->y) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 5u + 1u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a1au, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a1du);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
load_target_y: {
    const uint32_t address = (uint16_t)(registers->dp + 0xe2u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a1du, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a1fu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
store_sprite_y: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x13e8u + registers->y) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 5u + 1u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a1fu, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a22u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
set_accumulator: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a22u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0010u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8a24u);
}
store_slide_count: {
    const uint32_t address = (uint16_t)(registers->dp + 0xedu);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a24u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a26u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
load_start_x: {
    const uint32_t address = (uint16_t)(registers->dp + 0xdfu);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a26u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a28u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
compare_target_x: {
    const uint32_t address = (uint16_t)(registers->dp + 0xe1u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a28u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xc9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a2au);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
branch_no_carry: {
    const bool taken = !registers->c;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a2au, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x8a39u : 0x8a2cu);
    if (taken)
        goto load_target_x_2;
}
load_start_x_2: {
    const uint32_t address = (uint16_t)(registers->dp + 0xdfu);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a2cu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a2eu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
set_carry: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a2eu, 1u, span.instructions != 0u);
    registers->c = true;
    NativeSpanStep(&span, registers, cpu, 2u, 0x8a2fu);
}
subtract_target_x: {
    const uint32_t address = (uint16_t)(registers->dp + 0xe1u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a2fu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xe9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a31u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
store_distance_x: {
    const uint32_t address = (uint16_t)(registers->dp + 0xe3u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a31u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a33u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
set_accumulator_2: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a33u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0001u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8a35u);
}
store_step_x: {
    const uint32_t address = (uint16_t)(registers->dp + 0xe5u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a35u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a37u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
skip_ahead: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a37u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, 3u, 0x8a44u);
    goto finished;
}
load_target_x_2: {
    const uint32_t address = (uint16_t)(registers->dp + 0xe1u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a39u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a3bu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
set_carry_2: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a3bu, 1u, span.instructions != 0u);
    registers->c = true;
    NativeSpanStep(&span, registers, cpu, 2u, 0x8a3cu);
}
subtract_start_x: {
    const uint32_t address = (uint16_t)(registers->dp + 0xdfu);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a3cu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xe9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a3eu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
store_distance_x_2: {
    const uint32_t address = (uint16_t)(registers->dp + 0xe3u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a3eu, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a40u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
set_accumulator_3: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a40u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x00ffu, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8a42u);
}
store_step_x_2: {
    const uint32_t address = (uint16_t)(registers->dp + 0xe5u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a42u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a44u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
load_start_y: {
    const uint32_t address = (uint16_t)(registers->dp + 0xe0u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a44u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a46u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
compare_target_y: {
    const uint32_t address = (uint16_t)(registers->dp + 0xe2u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a46u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xc9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a48u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
branch_no_carry_2: {
    const bool taken = !registers->c;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a48u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x8a57u : 0x8a4au);
    if (taken)
        goto load_target_y_2;
}
load_start_y_2: {
    const uint32_t address = (uint16_t)(registers->dp + 0xe0u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a4au, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a4cu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
set_carry_3: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a4cu, 1u, span.instructions != 0u);
    registers->c = true;
    NativeSpanStep(&span, registers, cpu, 2u, 0x8a4du);
}
subtract_target_y: {
    const uint32_t address = (uint16_t)(registers->dp + 0xe2u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a4du, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xe9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a4fu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
store_distance_y: {
    const uint32_t address = (uint16_t)(registers->dp + 0xe4u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a4fu, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a51u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
set_accumulator_4: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a51u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0001u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8a53u);
}
store_step_y: {
    const uint32_t address = (uint16_t)(registers->dp + 0xe6u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a53u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a55u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
skip_ahead_2: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a55u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, 3u, 0x8a62u);
    goto finished;
}
load_target_y_2: {
    const uint32_t address = (uint16_t)(registers->dp + 0xe2u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a57u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a59u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
set_carry_4: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a59u, 1u, span.instructions != 0u);
    registers->c = true;
    NativeSpanStep(&span, registers, cpu, 2u, 0x8a5au);
}
subtract_start_y: {
    const uint32_t address = (uint16_t)(registers->dp + 0xe0u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a5au, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xe9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a5cu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
store_distance_y_2: {
    const uint32_t address = (uint16_t)(registers->dp + 0xe4u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a5cu, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a5eu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
set_accumulator_5: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a5eu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x00ffu, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8a60u);
}
store_step_y_2: {
    const uint32_t address = (uint16_t)(registers->dp + 0xe6u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a60u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a62u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
load_x_distance_x: {
    const uint32_t address = (uint16_t)(registers->dp + 0xe3u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 4u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address) ||
        !Lufia2DecompIsDecompressSourceByte(cart, high))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a62u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, Lufia2DecompReadData(registers, address, high, true), false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a64u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
store_x_target_x: {
    const uint32_t address = (uint16_t)(registers->dp + 0xe1u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 4u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address) ||
        !Lufia2DecompIsWramByte(high))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a64u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->x, true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a66u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
load_distance_x: {
    const uint32_t address = (uint16_t)(registers->dp + 0xe3u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a66u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a68u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
compare_distance_y: {
    const uint32_t address = (uint16_t)(registers->dp + 0xe4u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a68u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xc9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a6au);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
branch_carry: {
    const bool taken = registers->c;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a6au, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x8a9du : 0x8a6cu);
    if (taken)
        goto finished;
}
load_sprite_y_3: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x13e8u + registers->y) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x13e8u >> 8) != ((0x13e8u + registers->y) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a6cu, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a6fu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
set_carry_5: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a6fu, 1u, span.instructions != 0u);
    registers->c = true;
    NativeSpanStep(&span, registers, cpu, 2u, 0x8a70u);
}
subtract_step_y: {
    const uint32_t address = (uint16_t)(registers->dp + 0xe6u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a70u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xe9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a72u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
store_sprite_y_2: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x13e8u + registers->y) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 5u + 1u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a72u, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8a75u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
load_sprite_x_3: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x1388u + registers->y) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x1388u >> 8) != ((0x1388u + registers->y) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828a9du, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8aa0u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
set_carry_6: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828aa0u, 1u, span.instructions != 0u);
    registers->c = true;
    NativeSpanStep(&span, registers, cpu, 2u, 0x8aa1u);
}
subtract_step_x: {
    const uint32_t address = (uint16_t)(registers->dp + 0xe5u);
    const uint32_t high = (uint16_t)(address + 1u);
    const unsigned cycles = 3u + direct_penalty;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828aa1u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xe9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8aa3u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
store_sprite_x_2: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x1388u + registers->y) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 5u + 1u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828aa3u, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8aa6u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
finished:
    return CompleteMenuCursorSpan(&span, step_count);
}

#include "menu_cursor_span_support.h"

#if defined(_MSC_VER)
__declspec(noinline)
#elif defined(__GNUC__)
__attribute__((noinline))
#endif
int Lufia2DecompRunMenuCursorInputSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
                                              uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
                                              unsigned step_budget, long *step_count, const uint64_t *deadline) {
    uint32_t end_pc;
    if (pc >= 0x828720u && pc < 0x828750u)
        end_pc = 0x828750u;
    else if (pc >= 0x828750u && pc < 0x828753u)
        end_pc = 0x828753u;
    else if (pc >= 0x828753u && pc < 0x828760u)
        end_pc = 0x828760u;
    else if (pc >= 0x828760u && pc < 0x828764u)
        end_pc = 0x828764u;
    else if (pc >= 0x828764u && pc < 0x82878eu)
        end_pc = 0x82878eu;
    else if (pc >= 0x82878eu && pc < 0x828791u)
        end_pc = 0x828791u;
    else if (pc >= 0x828791u && pc < 0x8287a8u)
        end_pc = 0x8287a8u;
    else if (pc >= 0x8287a8u && pc < 0x8287acu)
        end_pc = 0x8287acu;
    else if (pc >= 0x8287acu && pc < 0x8287b5u)
        end_pc = 0x8287b5u;
    else if (pc >= 0x8287b5u && pc < 0x8287b9u)
        end_pc = 0x8287b9u;
    else if (pc >= 0x8287b9u && pc < 0x8287cfu)
        end_pc = 0x8287cfu;
    else if (pc >= 0x8287cfu && pc < 0x8287d2u)
        end_pc = 0x8287d2u;
    else if (pc >= 0x8287d2u && pc < 0x8287e6u)
        end_pc = 0x8287e6u;
    else if (pc >= 0x8287e6u && pc < 0x8287eau)
        end_pc = 0x8287eau;
    else if (pc >= 0x8287eau && pc < 0x8287f2u)
        end_pc = 0x8287f2u;
    else if (pc >= 0x8287f2u && pc < 0x8287f5u)
        end_pc = 0x8287f5u;
    else if (pc >= 0x8287f5u && pc < 0x828812u)
        end_pc = 0x828812u;
    else if (pc >= 0x828812u && pc < 0x828815u)
        end_pc = 0x828815u;
    else if (pc >= 0x828815u && pc < 0x828823u)
        end_pc = 0x828823u;
    else if (pc >= 0x828823u && pc < 0x828827u)
        end_pc = 0x828827u;
    else if (pc >= 0x828827u && pc < 0x82882au)
        end_pc = 0x82882au;
    else if (pc >= 0x82882au && pc < 0x828836u)
        end_pc = 0x828836u;
    else if (pc >= 0x828836u && pc < 0x828839u)
        end_pc = 0x828839u;
    else if (pc >= 0x828839u && pc < 0x828845u)
        end_pc = 0x828845u;
    else if (pc >= 0x828845u && pc < 0x828848u)
        end_pc = 0x828848u;
    else if (pc >= 0x828848u && pc < 0x828856u)
        end_pc = 0x828856u;
    else if (pc >= 0x828856u && pc < 0x82885au)
        end_pc = 0x82885au;
    else if (pc >= 0x82885au && pc < 0x82885du)
        end_pc = 0x82885du;
    else if (pc >= 0x82885du && pc < 0x828868u)
        end_pc = 0x828868u;
    else if (pc >= 0x828868u && pc < 0x82886cu)
        end_pc = 0x82886cu;
    else if (pc >= 0x82886cu && pc < 0x82886fu)
        end_pc = 0x82886fu;
    else if (pc >= 0x82886fu && pc < 0x82887bu)
        end_pc = 0x82887bu;
    else if (pc >= 0x82887bu && pc < 0x82887eu)
        end_pc = 0x82887eu;
    else if (pc >= 0x82887eu && pc < 0x82888au)
        end_pc = 0x82888au;
    else if (pc >= 0x82888au && pc < 0x82888du)
        end_pc = 0x82888du;
    else if (pc >= 0x82888du && pc < 0x828894u)
        end_pc = 0x828894u;
    else if (pc >= 0x828894u && pc < 0x828897u)
        end_pc = 0x828897u;
    else if (pc >= 0x828897u && pc < 0x82889au)
        end_pc = 0x82889au;
    else if (pc >= 0x82889au && pc < 0x82889cu)
        end_pc = 0x82889cu;
    else
        return 0;
    bool width_neutral = false;
    bool byte_accumulator = false;
    switch (pc) {
    case 0x828720u: byte_accumulator = true; break;
    case 0x828723u: byte_accumulator = true; break;
    case 0x828725u: byte_accumulator = true; break;
    case 0x828727u: byte_accumulator = true; break;
    case 0x82872au: byte_accumulator = true; break;
    case 0x82872du: byte_accumulator = true; break;
    case 0x82872fu: byte_accumulator = true; break;
    case 0x828731u: byte_accumulator = true; break;
    case 0x828734u: byte_accumulator = true; break;
    case 0x828736u: byte_accumulator = true; break;
    case 0x828739u: byte_accumulator = true; break;
    case 0x82873bu: byte_accumulator = true; break;
    case 0x82873eu: byte_accumulator = true; break;
    case 0x828741u: byte_accumulator = true; break;
    case 0x828744u: byte_accumulator = true; break;
    case 0x828747u: byte_accumulator = true; break;
    case 0x828748u: byte_accumulator = true; break;
    case 0x82874bu: byte_accumulator = true; break;
    case 0x82874eu: byte_accumulator = true; break;
    case 0x828750u: byte_accumulator = true; break;
    case 0x828753u: byte_accumulator = true; break;
    case 0x828756u: byte_accumulator = true; break;
    case 0x828759u: byte_accumulator = true; break;
    case 0x82875bu: byte_accumulator = true; break;
    case 0x82875eu: byte_accumulator = true; break;
    case 0x828760u: byte_accumulator = true; break;
    case 0x828764u: byte_accumulator = true; break;
    case 0x828767u: byte_accumulator = true; break;
    case 0x828769u: byte_accumulator = true; break;
    case 0x82876bu: byte_accumulator = true; break;
    case 0x82876eu: byte_accumulator = true; break;
    case 0x828771u: byte_accumulator = true; break;
    case 0x828773u: byte_accumulator = true; break;
    case 0x828776u: byte_accumulator = true; break;
    case 0x828779u: byte_accumulator = true; break;
    case 0x82877bu: byte_accumulator = true; break;
    case 0x82877eu: byte_accumulator = true; break;
    case 0x828780u: byte_accumulator = true; break;
    case 0x828783u: byte_accumulator = true; break;
    case 0x828786u: byte_accumulator = true; break;
    case 0x828789u: byte_accumulator = true; break;
    case 0x82878cu: byte_accumulator = true; break;
    case 0x82878eu: byte_accumulator = true; break;
    case 0x828791u: byte_accumulator = true; break;
    case 0x828794u: byte_accumulator = true; break;
    case 0x828797u: byte_accumulator = true; break;
    case 0x828799u: byte_accumulator = true; break;
    case 0x82879bu: byte_accumulator = true; break;
    case 0x82879eu: byte_accumulator = true; break;
    case 0x8287a1u: byte_accumulator = true; break;
    case 0x8287a3u: byte_accumulator = true; break;
    case 0x8287a6u: byte_accumulator = true; break;
    case 0x8287a8u: byte_accumulator = true; break;
    case 0x8287acu: byte_accumulator = true; break;
    case 0x8287afu: byte_accumulator = true; break;
    case 0x8287b1u: byte_accumulator = true; break;
    case 0x8287b3u: byte_accumulator = true; break;
    case 0x8287b5u: byte_accumulator = true; break;
    case 0x8287b9u: byte_accumulator = true; break;
    case 0x8287bcu: byte_accumulator = true; break;
    case 0x8287bfu: byte_accumulator = true; break;
    case 0x8287c1u: byte_accumulator = true; break;
    case 0x8287c3u: byte_accumulator = true; break;
    case 0x8287c6u: byte_accumulator = true; break;
    case 0x8287c7u: byte_accumulator = true; break;
    case 0x8287cau: byte_accumulator = true; break;
    case 0x8287cdu: byte_accumulator = true; break;
    case 0x8287cfu: byte_accumulator = true; break;
    case 0x8287d2u: byte_accumulator = true; break;
    case 0x8287d5u: byte_accumulator = true; break;
    case 0x8287d8u: byte_accumulator = true; break;
    case 0x8287dau: byte_accumulator = true; break;
    case 0x8287ddu: byte_accumulator = true; break;
    case 0x8287e0u: byte_accumulator = true; break;
    case 0x8287e2u: byte_accumulator = true; break;
    case 0x8287e4u: byte_accumulator = true; break;
    case 0x8287e6u: byte_accumulator = true; break;
    case 0x8287eau: byte_accumulator = true; break;
    case 0x8287edu: byte_accumulator = true; break;
    case 0x8287f0u: byte_accumulator = true; break;
    case 0x8287f2u: byte_accumulator = true; break;
    case 0x8287f5u: byte_accumulator = true; break;
    case 0x8287f8u: byte_accumulator = true; break;
    case 0x8287fbu: byte_accumulator = true; break;
    case 0x8287fdu: byte_accumulator = true; break;
    case 0x828800u: byte_accumulator = true; break;
    case 0x828803u: byte_accumulator = true; break;
    case 0x828805u: byte_accumulator = true; break;
    case 0x828808u: byte_accumulator = true; break;
    case 0x82880bu: byte_accumulator = true; break;
    case 0x82880eu: byte_accumulator = true; break;
    case 0x828810u: byte_accumulator = true; break;
    case 0x828812u: byte_accumulator = true; break;
    case 0x828815u: byte_accumulator = true; break;
    case 0x828817u: byte_accumulator = true; break;
    case 0x82881au: byte_accumulator = true; break;
    case 0x82881du: byte_accumulator = true; break;
    case 0x82881fu: byte_accumulator = true; break;
    case 0x828821u: byte_accumulator = true; break;
    case 0x828823u: byte_accumulator = true; break;
    case 0x828827u: byte_accumulator = true; break;
    case 0x82882au: byte_accumulator = true; break;
    case 0x82882cu: byte_accumulator = true; break;
    case 0x82882fu: byte_accumulator = true; break;
    case 0x828832u: byte_accumulator = true; break;
    case 0x828834u: byte_accumulator = true; break;
    case 0x828836u: byte_accumulator = true; break;
    case 0x828839u: byte_accumulator = true; break;
    case 0x82883bu: byte_accumulator = true; break;
    case 0x82883eu: byte_accumulator = true; break;
    case 0x828841u: byte_accumulator = true; break;
    case 0x828843u: byte_accumulator = true; break;
    case 0x828845u: byte_accumulator = true; break;
    case 0x828848u: byte_accumulator = true; break;
    case 0x82884au: byte_accumulator = true; break;
    case 0x82884du: byte_accumulator = true; break;
    case 0x828850u: byte_accumulator = true; break;
    case 0x828852u: byte_accumulator = true; break;
    case 0x828854u: byte_accumulator = true; break;
    case 0x828856u: byte_accumulator = true; break;
    case 0x82885au: byte_accumulator = true; break;
    case 0x82885du: byte_accumulator = true; break;
    case 0x82885fu: byte_accumulator = true; break;
    case 0x828862u: byte_accumulator = true; break;
    case 0x828864u: byte_accumulator = true; break;
    case 0x828866u: byte_accumulator = true; break;
    case 0x828868u: byte_accumulator = true; break;
    case 0x82886cu: byte_accumulator = true; break;
    case 0x82886fu: byte_accumulator = true; break;
    case 0x828871u: byte_accumulator = true; break;
    case 0x828874u: byte_accumulator = true; break;
    case 0x828877u: byte_accumulator = true; break;
    case 0x828879u: byte_accumulator = true; break;
    case 0x82887bu: byte_accumulator = true; break;
    case 0x82887eu: byte_accumulator = true; break;
    case 0x828880u: byte_accumulator = true; break;
    case 0x828883u: byte_accumulator = true; break;
    case 0x828886u: byte_accumulator = true; break;
    case 0x828888u: byte_accumulator = true; break;
    case 0x82888au: byte_accumulator = true; break;
    case 0x82888du: byte_accumulator = true; break;
    case 0x82888fu: byte_accumulator = true; break;
    case 0x828892u: width_neutral = true; break;
    case 0x828894u: byte_accumulator = true; break;
    case 0x828897u: byte_accumulator = true; break;
    case 0x82889au: byte_accumulator = true; break;
    default: break;
    }
    if (!MenuCursorReady(registers, cpu, step_budget, false, byte_accumulator,
            width_neutral, pc, end_pc))
        return 0;
    const Cart *cart = MenuCursorRom(registers, pc, opcode, 0x828720u,
        "\xad\xac\x14\x89\x08\xf0\x40\xde\xeb\x14\xbd\xeb\x14\xc9\x00\x10\x2d\xbd\xc1\x14\xf0\x0e\xbd\xc1"
        "\x14\x09\x80\x9d\xc1\x14\x9e\xeb\x14\x4c\x92\x88\xbd\xf7\x14\x3a\x9d\xeb\x14\xbd\xc7\x14\xf0\x0e"
        "\x20\xa0\x88\xad\xb3\x14\xdd\xc7\x14\x30\x4b\x9e\xeb\x14\xa9\x00\x22\x3b\x95\x80\x4c\x92\x88\x89"
        "\x04\xf0\x44\xfe\xeb\x14\xbd\xc1\x14\xf0\x16\xbd\xeb\x14\xdd\xf7\x14\x30\x2b\xbd\xc1\x14\x09\x40"
        "\x9d\xc1\x14\xde\xeb\x14\x4c\x92\x88\xbd\xc7\x14\xf0\x0d\x20\xa0\x88\xad\xb3\x14\xdd\xc7\x14\x30"
        "\x0d\x80\x08\xbd\xeb\x14\xdd\xf7\x14\x30\x03\x9e\xeb\x14\xa9\x00\x22\x3b\x95\x80\x4c\x92\x88\x89"
        "\x02\xf0\x2d\xa9\x00\x22\x3b\x95\x80\xde\xd9\x14\xbd\xd9\x14\xc9\x00\x10\x1a\xbd\xf1\x14\x3a\x9d"
        "\xd9\x14\xbd\xc7\x14\xf0\x0e\x20\xa0\x88\xad\xb3\x14\xdd\xc7\x14\x30\x03\x9e\xd9\x14\x4c\x92\x88"
        "\x89\x01\xf0\x27\xa9\x00\x22\x3b\x95\x80\xfe\xd9\x14\xbd\xc7\x14\xf0\x0b\x20\xa0\x88\xad\xb3\x14"
        "\xdd\xc7\x14\x10\x08\xbd\xd9\x14\xdd\xf1\x14\x30\x03\x9e\xd9\x14\x4c\x92\x88\xad\xab\x14\x89\x80"
        "\xf0\x08\x20\xa0\x88\xa9\x02\x4c\x9c\x88\xad\xac\x14\x89\x80\xf0\x0e\xa9\x01\x22\x3b\x95\x80\x20"
        "\xa0\x88\xa9\x03\x4c\x9c\x88\xad\xab\x14\x89\x40\xf0\x08\x20\xa0\x88\xa9\x04\x4c\x9c\x88\xad\xac"
        "\x14\x89\x40\xf0\x08\x20\xa0\x88\xa9\x05\x4c\x9c\x88\xad\xab\x14\x89\x20\xf0\x0e\xa9\x00\x22\x3b"
        "\x95\x80\x20\xa0\x88\xa9\x06\x4c\x9c\x88\x89\x10\xf0\x0e\xa9\x00\x22\x3b\x95\x80\x20\xa0\x88\xa9"
        "\x07\x4c\x9c\x88\xad\xac\x14\x89\x10\xf0\x08\x20\xa0\x88\xa9\x08\x4c\x9c\x88\xad\xac\x14\x89\x20"
        "\xf0\x14\x20\xa0\x88\xa9\x09\x4c\x9c\x88\xe2\x20\x20\xa0\x88\x20\xcb\x88\xa9\x01", 380u);
    if (!cart)
        return 0;
    NativeSpanState span = {BufferSpanCycleBudget(cpu, *deadline), step_budget, 0, 0, 0, 0};
    switch (pc) {
    case 0x828720u: goto load_pressed_b;
    case 0x828723u: goto test_accumulator_bits;
    case 0x828725u: goto branch_equal;
    case 0x828727u: goto decrement_item_row;
    case 0x82872au: goto load_item_row;
    case 0x82872du: goto compare_accumulator;
    case 0x82872fu: goto branch_positive;
    case 0x828731u: goto load_item_flags;
    case 0x828734u: goto branch_equal_2;
    case 0x828736u: goto load_item_flags_2;
    case 0x828739u: goto set_accumulator_bits;
    case 0x82873bu: goto store_item_flags;
    case 0x82873eu: goto clear_item_row;
    case 0x828741u: goto skip_ahead;
    case 0x828744u: goto load_item_rows;
    case 0x828747u: goto decrement_accumulator;
    case 0x828748u: goto store_item_row;
    case 0x82874bu: goto load_item_limit;
    case 0x82874eu: goto branch_equal_3;
    case 0x828750u: goto call_8288a0;
    case 0x828753u: goto load_list_index;
    case 0x828756u: goto compare_item_limit;
    case 0x828759u: goto branch_negative;
    case 0x82875bu: goto clear_item_row_2;
    case 0x82875eu: goto set_accumulator;
    case 0x828760u: goto call_80953b;
    case 0x828764u: goto skip_ahead_2;
    case 0x828767u: goto test_accumulator_bits_2;
    case 0x828769u: goto branch_equal_4;
    case 0x82876bu: goto increment_item_row;
    case 0x82876eu: goto load_item_flags_3;
    case 0x828771u: goto branch_equal_5;
    case 0x828773u: goto load_item_row_2;
    case 0x828776u: goto compare_item_rows;
    case 0x828779u: goto branch_negative_2;
    case 0x82877bu: goto load_item_flags_4;
    case 0x82877eu: goto set_accumulator_bits_2;
    case 0x828780u: goto store_item_flags_2;
    case 0x828783u: goto decrement_item_row_2;
    case 0x828786u: goto skip_ahead_3;
    case 0x828789u: goto load_item_limit_2;
    case 0x82878cu: goto branch_equal_6;
    case 0x82878eu: goto call_8288a0_2;
    case 0x828791u: goto load_list_index_2;
    case 0x828794u: goto compare_item_limit_2;
    case 0x828797u: goto branch_negative_3;
    case 0x828799u: goto skip_ahead_4;
    case 0x82879bu: goto load_item_row_3;
    case 0x82879eu: goto compare_item_rows_2;
    case 0x8287a1u: goto branch_negative_4;
    case 0x8287a3u: goto clear_item_row_3;
    case 0x8287a6u: goto set_accumulator_2;
    case 0x8287a8u: goto call_80953b_2;
    case 0x8287acu: goto skip_ahead_5;
    case 0x8287afu: goto test_accumulator_bits_3;
    case 0x8287b1u: goto branch_equal_7;
    case 0x8287b3u: goto set_accumulator_3;
    case 0x8287b5u: goto call_80953b_3;
    case 0x8287b9u: goto decrement_item_column;
    case 0x8287bcu: goto load_item_column;
    case 0x8287bfu: goto compare_accumulator_2;
    case 0x8287c1u: goto branch_positive_2;
    case 0x8287c3u: goto load_item_columns;
    case 0x8287c6u: goto decrement_accumulator_2;
    case 0x8287c7u: goto store_item_column;
    case 0x8287cau: goto load_item_limit_3;
    case 0x8287cdu: goto branch_equal_8;
    case 0x8287cfu: goto call_8288a0_3;
    case 0x8287d2u: goto load_list_index_3;
    case 0x8287d5u: goto compare_item_limit_3;
    case 0x8287d8u: goto branch_negative_5;
    case 0x8287dau: goto clear_item_column;
    case 0x8287ddu: goto skip_ahead_6;
    case 0x8287e0u: goto test_accumulator_bits_4;
    case 0x8287e2u: goto branch_equal_9;
    case 0x8287e4u: goto set_accumulator_4;
    case 0x8287e6u: goto call_80953b_4;
    case 0x8287eau: goto increment_item_column;
    case 0x8287edu: goto load_item_limit_4;
    case 0x8287f0u: goto branch_equal_10;
    case 0x8287f2u: goto call_8288a0_4;
    case 0x8287f5u: goto load_list_index_4;
    case 0x8287f8u: goto compare_item_limit_4;
    case 0x8287fbu: goto branch_positive_3;
    case 0x8287fdu: goto load_item_column_2;
    case 0x828800u: goto compare_item_columns;
    case 0x828803u: goto branch_negative_6;
    case 0x828805u: goto clear_item_column_2;
    case 0x828808u: goto skip_ahead_7;
    case 0x82880bu: goto load_pressed_a;
    case 0x82880eu: goto test_accumulator_bits_5;
    case 0x828810u: goto branch_equal_11;
    case 0x828812u: goto call_8288a0_5;
    case 0x828815u: goto set_accumulator_5;
    case 0x828817u: goto skip_ahead_8;
    case 0x82881au: goto load_pressed_b_2;
    case 0x82881du: goto test_accumulator_bits_6;
    case 0x82881fu: goto branch_equal_12;
    case 0x828821u: goto set_accumulator_6;
    case 0x828823u: goto call_80953b_5;
    case 0x828827u: goto call_8288a0_6;
    case 0x82882au: goto set_accumulator_7;
    case 0x82882cu: goto skip_ahead_9;
    case 0x82882fu: goto load_pressed_a_2;
    case 0x828832u: goto test_accumulator_bits_7;
    case 0x828834u: goto branch_equal_13;
    case 0x828836u: goto call_8288a0_7;
    case 0x828839u: goto set_accumulator_8;
    case 0x82883bu: goto skip_ahead_10;
    case 0x82883eu: goto load_pressed_b_3;
    case 0x828841u: goto test_accumulator_bits_8;
    case 0x828843u: goto branch_equal_14;
    case 0x828845u: goto call_8288a0_8;
    case 0x828848u: goto set_accumulator_9;
    case 0x82884au: goto skip_ahead_11;
    case 0x82884du: goto load_pressed_a_3;
    case 0x828850u: goto test_accumulator_bits_9;
    case 0x828852u: goto branch_equal_15;
    case 0x828854u: goto set_accumulator_10;
    case 0x828856u: goto call_80953b_6;
    case 0x82885au: goto call_8288a0_9;
    case 0x82885du: goto set_accumulator_11;
    case 0x82885fu: goto skip_ahead_12;
    case 0x828862u: goto test_accumulator_bits_10;
    case 0x828864u: goto branch_equal_16;
    case 0x828866u: goto set_accumulator_12;
    case 0x828868u: goto call_80953b_7;
    case 0x82886cu: goto call_8288a0_10;
    case 0x82886fu: goto set_accumulator_13;
    case 0x828871u: goto skip_ahead_13;
    case 0x828874u: goto load_pressed_b_4;
    case 0x828877u: goto test_accumulator_bits_11;
    case 0x828879u: goto branch_equal_17;
    case 0x82887bu: goto call_8288a0_11;
    case 0x82887eu: goto set_accumulator_14;
    case 0x828880u: goto skip_ahead_14;
    case 0x828883u: goto load_pressed_b_5;
    case 0x828886u: goto test_accumulator_bits_12;
    case 0x828888u: goto branch_equal_18;
    case 0x82888au: goto call_8288a0_12;
    case 0x82888du: goto set_accumulator_15;
    case 0x82888fu: goto skip_ahead_15;
    case 0x828892u: goto narrow_accumulator;
    case 0x828894u: goto call_8288a0_13;
    case 0x828897u: goto call_8288cb;
    case 0x82889au: goto set_accumulator_16;
    default: return 0;
    }
load_pressed_b: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14acu) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828720u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8723u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
test_accumulator_bits: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828723u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x89u, 0x0008u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8725u);
}
branch_equal: {
    const bool taken = registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828725u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x8767u : 0x8727u);
    if (taken)
        goto finished;
}
decrement_item_row: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14ebu + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 8u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828727u, 3u, span.instructions != 0u);
    Lufia2DecompModifyWram(registers, 0xdeu, address, high, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x872au);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
load_item_row: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14ebu + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x14ebu >> 8) != ((0x14ebu + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x82872au, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x872du);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
compare_accumulator: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x82872du, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xc9u, 0x0000u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x872fu);
}
branch_positive: {
    const bool taken = !registers->n;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x82872fu, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x875eu : 0x8731u);
    if (taken)
        goto finished;
}
load_item_flags: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14c1u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x14c1u >> 8) != ((0x14c1u + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828731u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8734u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
branch_equal_2: {
    const bool taken = registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828734u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x8744u : 0x8736u);
    if (taken)
        goto load_item_rows;
}
load_item_flags_2: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14c1u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x14c1u >> 8) != ((0x14c1u + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828736u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8739u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
set_accumulator_bits: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828739u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x09u, 0x0080u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x873bu);
}
store_item_flags: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14c1u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 6u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x82873bu, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x873eu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
clear_item_row: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14ebu + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 6u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x82873eu, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, 0u, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8741u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
skip_ahead: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828741u, 3u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, 3u, 0x8892u);
    goto finished;
}
load_item_rows: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14f7u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x14f7u >> 8) != ((0x14f7u + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828744u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8747u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
decrement_accumulator: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828747u, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, (uint16_t)((registers->a - 1u) & 0xffu), true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8748u);
}
store_item_row: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14ebu + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 6u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828748u, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x874bu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
load_item_limit: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14c7u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x14c7u >> 8) != ((0x14c7u + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x82874bu, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x874eu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
branch_equal_3: {
    const bool taken = registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x82874eu, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x875eu : 0x8750u);
    if (taken)
        goto finished;
    goto finished;
}
call_8288a0: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x828750u);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x828750u, 0x20u, 0x8288a0u, false, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
load_list_index: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14b3u) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828753u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8756u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
compare_item_limit: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14c7u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x14c7u >> 8) != ((0x14c7u + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828756u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xc9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8759u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
branch_negative: {
    const bool taken = registers->n;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828759u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x87a6u : 0x875bu);
    if (taken)
        goto finished;
}
clear_item_row_2: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14ebu + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 6u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x82875bu, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, 0u, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x875eu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
set_accumulator: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x82875eu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0000u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8760u);
    goto finished;
}
call_80953b: {
    if (!NativeSpanStepAllowed(&span, cpu, 8u, *deadline) || registers->sp < 0x1f03u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x828760u);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x828760u, 0x22u, 0x80953bu, true, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
skip_ahead_2: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828764u, 3u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, 3u, 0x8892u);
    goto finished;
}
test_accumulator_bits_2: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828767u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x89u, 0x0004u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8769u);
}
branch_equal_4: {
    const bool taken = registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828769u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x87afu : 0x876bu);
    if (taken)
        goto finished;
}
increment_item_row: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14ebu + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 8u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x82876bu, 3u, span.instructions != 0u);
    Lufia2DecompModifyWram(registers, 0xfeu, address, high, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x876eu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
load_item_flags_3: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14c1u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x14c1u >> 8) != ((0x14c1u + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x82876eu, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8771u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
branch_equal_5: {
    const bool taken = registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828771u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x8789u : 0x8773u);
    if (taken)
        goto load_item_limit_2;
}
load_item_row_2: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14ebu + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x14ebu >> 8) != ((0x14ebu + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828773u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8776u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
compare_item_rows: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14f7u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x14f7u >> 8) != ((0x14f7u + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828776u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xc9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8779u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
branch_negative_2: {
    const bool taken = registers->n;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828779u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x87a6u : 0x877bu);
    if (taken)
        goto finished;
}
load_item_flags_4: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14c1u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x14c1u >> 8) != ((0x14c1u + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x82877bu, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x877eu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
set_accumulator_bits_2: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x82877eu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x09u, 0x0040u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8780u);
}
store_item_flags_2: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14c1u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 6u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828780u, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8783u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
decrement_item_row_2: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14ebu + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 8u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828783u, 3u, span.instructions != 0u);
    Lufia2DecompModifyWram(registers, 0xdeu, address, high, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8786u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
skip_ahead_3: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828786u, 3u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, 3u, 0x8892u);
    goto finished;
}
load_item_limit_2: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14c7u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x14c7u >> 8) != ((0x14c7u + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828789u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x878cu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
branch_equal_6: {
    const bool taken = registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x82878cu, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x879bu : 0x878eu);
    if (taken)
        goto finished;
    goto finished;
}
call_8288a0_2: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x82878eu);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x82878eu, 0x20u, 0x8288a0u, false, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
load_list_index_2: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14b3u) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828791u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8794u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
compare_item_limit_2: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14c7u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x14c7u >> 8) != ((0x14c7u + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828794u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xc9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8797u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
branch_negative_3: {
    const bool taken = registers->n;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828797u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x87a6u : 0x8799u);
    if (taken)
        goto set_accumulator_2;
}
skip_ahead_4: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828799u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, 3u, 0x87a3u);
    goto finished;
}
load_item_row_3: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14ebu + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x14ebu >> 8) != ((0x14ebu + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x82879bu, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x879eu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
compare_item_rows_2: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14f7u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x14f7u >> 8) != ((0x14f7u + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x82879eu, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xc9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x87a1u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
branch_negative_4: {
    const bool taken = registers->n;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287a1u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x87a6u : 0x87a3u);
    if (taken)
        goto set_accumulator_2;
}
clear_item_row_3: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14ebu + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 6u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287a3u, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, 0u, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x87a6u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
set_accumulator_2: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287a6u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0000u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x87a8u);
    goto finished;
}
call_80953b_2: {
    if (!NativeSpanStepAllowed(&span, cpu, 8u, *deadline) || registers->sp < 0x1f03u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x8287a8u);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x8287a8u, 0x22u, 0x80953bu, true, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
skip_ahead_5: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287acu, 3u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, 3u, 0x8892u);
    goto finished;
}
test_accumulator_bits_3: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287afu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x89u, 0x0002u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x87b1u);
}
branch_equal_7: {
    const bool taken = registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287b1u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x87e0u : 0x87b3u);
    if (taken)
        goto finished;
}
set_accumulator_3: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287b3u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0000u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x87b5u);
    goto finished;
}
call_80953b_3: {
    if (!NativeSpanStepAllowed(&span, cpu, 8u, *deadline) || registers->sp < 0x1f03u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x8287b5u);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x8287b5u, 0x22u, 0x80953bu, true, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
decrement_item_column: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14d9u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 8u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287b9u, 3u, span.instructions != 0u);
    Lufia2DecompModifyWram(registers, 0xdeu, address, high, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x87bcu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
load_item_column: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14d9u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x14d9u >> 8) != ((0x14d9u + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287bcu, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x87bfu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
compare_accumulator_2: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287bfu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xc9u, 0x0000u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x87c1u);
}
branch_positive_2: {
    const bool taken = !registers->n;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287c1u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x87ddu : 0x87c3u);
    if (taken)
        goto finished;
}
load_item_columns: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14f1u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x14f1u >> 8) != ((0x14f1u + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287c3u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x87c6u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
decrement_accumulator_2: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287c6u, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, (uint16_t)((registers->a - 1u) & 0xffu), true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x87c7u);
}
store_item_column: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14d9u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 6u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287c7u, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x87cau);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
load_item_limit_3: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14c7u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x14c7u >> 8) != ((0x14c7u + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287cau, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x87cdu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
branch_equal_8: {
    const bool taken = registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287cdu, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x87ddu : 0x87cfu);
    if (taken)
        goto finished;
    goto finished;
}
call_8288a0_3: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x8287cfu);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x8287cfu, 0x20u, 0x8288a0u, false, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
load_list_index_3: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14b3u) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287d2u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x87d5u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
compare_item_limit_3: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14c7u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x14c7u >> 8) != ((0x14c7u + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287d5u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xc9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x87d8u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
branch_negative_5: {
    const bool taken = registers->n;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287d8u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x87ddu : 0x87dau);
    if (taken)
        goto skip_ahead_6;
}
clear_item_column: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14d9u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 6u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287dau, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, 0u, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x87ddu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
skip_ahead_6: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287ddu, 3u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, 3u, 0x8892u);
    goto finished;
}
test_accumulator_bits_4: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287e0u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x89u, 0x0001u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x87e2u);
}
branch_equal_9: {
    const bool taken = registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287e2u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x880bu : 0x87e4u);
    if (taken)
        goto finished;
}
set_accumulator_4: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287e4u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0000u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x87e6u);
    goto finished;
}
call_80953b_4: {
    if (!NativeSpanStepAllowed(&span, cpu, 8u, *deadline) || registers->sp < 0x1f03u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x8287e6u);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x8287e6u, 0x22u, 0x80953bu, true, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
increment_item_column: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14d9u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 8u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287eau, 3u, span.instructions != 0u);
    Lufia2DecompModifyWram(registers, 0xfeu, address, high, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x87edu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
load_item_limit_4: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14c7u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x14c7u >> 8) != ((0x14c7u + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287edu, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x87f0u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
branch_equal_10: {
    const bool taken = registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287f0u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x87fdu : 0x87f2u);
    if (taken)
        goto finished;
    goto finished;
}
call_8288a0_4: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x8287f2u);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x8287f2u, 0x20u, 0x8288a0u, false, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
load_list_index_4: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14b3u) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287f5u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x87f8u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
compare_item_limit_4: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14c7u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x14c7u >> 8) != ((0x14c7u + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287f8u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xc9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x87fbu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
branch_positive_3: {
    const bool taken = !registers->n;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287fbu, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x8805u : 0x87fdu);
    if (taken)
        goto clear_item_column_2;
}
load_item_column_2: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14d9u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x14d9u >> 8) != ((0x14d9u + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x8287fdu, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8800u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
compare_item_columns: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14f1u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + ((0x14f1u >> 8) != ((0x14f1u + registers->x) >> 8));
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828800u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xc9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8803u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
branch_negative_6: {
    const bool taken = registers->n;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828803u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x8808u : 0x8805u);
    if (taken)
        goto skip_ahead_7;
}
clear_item_column_2: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14d9u + registers->x) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 6u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsWramByte(address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828805u, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, 0u, false);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8808u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
skip_ahead_7: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828808u, 3u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, 3u, 0x8892u);
    goto finished;
}
load_pressed_a: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14abu) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x82880bu, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x880eu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
test_accumulator_bits_5: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x82880eu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x89u, 0x0080u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8810u);
}
branch_equal_11: {
    const bool taken = registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828810u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x881au : 0x8812u);
    if (taken)
        goto finished;
    goto finished;
}
call_8288a0_5: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x828812u);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x828812u, 0x20u, 0x8288a0u, false, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
set_accumulator_5: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828815u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0002u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8817u);
}
skip_ahead_8: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828817u, 3u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, 3u, 0x889cu);
    goto finished;
}
load_pressed_b_2: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14acu) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x82881au, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x881du);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
test_accumulator_bits_6: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x82881du, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x89u, 0x0080u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x881fu);
}
branch_equal_12: {
    const bool taken = registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x82881fu, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x882fu : 0x8821u);
    if (taken)
        goto finished;
}
set_accumulator_6: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828821u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0001u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8823u);
    goto finished;
}
call_80953b_5: {
    if (!NativeSpanStepAllowed(&span, cpu, 8u, *deadline) || registers->sp < 0x1f03u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x828823u);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x828823u, 0x22u, 0x80953bu, true, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
call_8288a0_6: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x828827u);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x828827u, 0x20u, 0x8288a0u, false, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
set_accumulator_7: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x82882au, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0003u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x882cu);
}
skip_ahead_9: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x82882cu, 3u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, 3u, 0x889cu);
    goto finished;
}
load_pressed_a_2: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14abu) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x82882fu, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8832u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
test_accumulator_bits_7: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828832u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x89u, 0x0040u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8834u);
}
branch_equal_13: {
    const bool taken = registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828834u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x883eu : 0x8836u);
    if (taken)
        goto finished;
    goto finished;
}
call_8288a0_7: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x828836u);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x828836u, 0x20u, 0x8288a0u, false, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
set_accumulator_8: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828839u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0004u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x883bu);
}
skip_ahead_10: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x82883bu, 3u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, 3u, 0x889cu);
    goto finished;
}
load_pressed_b_3: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14acu) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x82883eu, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8841u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
test_accumulator_bits_8: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828841u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x89u, 0x0040u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8843u);
}
branch_equal_14: {
    const bool taken = registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828843u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x884du : 0x8845u);
    if (taken)
        goto finished;
    goto finished;
}
call_8288a0_8: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x828845u);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x828845u, 0x20u, 0x8288a0u, false, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
set_accumulator_9: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828848u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0005u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x884au);
}
skip_ahead_11: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x82884au, 3u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, 3u, 0x889cu);
    goto finished;
}
load_pressed_a_3: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14abu) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x82884du, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8850u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
test_accumulator_bits_9: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828850u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x89u, 0x0020u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8852u);
}
branch_equal_15: {
    const bool taken = registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828852u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x8862u : 0x8854u);
    if (taken)
        goto finished;
}
set_accumulator_10: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828854u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0000u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8856u);
    goto finished;
}
call_80953b_6: {
    if (!NativeSpanStepAllowed(&span, cpu, 8u, *deadline) || registers->sp < 0x1f03u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x828856u);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x828856u, 0x22u, 0x80953bu, true, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
call_8288a0_9: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x82885au);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x82885au, 0x20u, 0x8288a0u, false, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
set_accumulator_11: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x82885du, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0006u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x885fu);
}
skip_ahead_12: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x82885fu, 3u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, 3u, 0x889cu);
    goto finished;
}
test_accumulator_bits_10: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828862u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x89u, 0x0010u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8864u);
}
branch_equal_16: {
    const bool taken = registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828864u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x8874u : 0x8866u);
    if (taken)
        goto finished;
}
set_accumulator_12: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828866u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0000u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8868u);
    goto finished;
}
call_80953b_7: {
    if (!NativeSpanStepAllowed(&span, cpu, 8u, *deadline) || registers->sp < 0x1f03u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x828868u);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x828868u, 0x22u, 0x80953bu, true, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
call_8288a0_10: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x82886cu);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x82886cu, 0x20u, 0x8288a0u, false, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
set_accumulator_13: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x82886fu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0007u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8871u);
}
skip_ahead_13: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828871u, 3u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, 3u, 0x889cu);
    goto finished;
}
load_pressed_b_4: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14acu) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828874u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8877u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
test_accumulator_bits_11: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828877u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x89u, 0x0010u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8879u);
}
branch_equal_17: {
    const bool taken = registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828879u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x8883u : 0x887bu);
    if (taken)
        goto finished;
    goto finished;
}
call_8288a0_11: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x82887bu);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x82887bu, 0x20u, 0x8288a0u, false, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
set_accumulator_14: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x82887eu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0008u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8880u);
}
skip_ahead_14: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828880u, 3u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, 3u, 0x889cu);
    goto finished;
}
load_pressed_b_5: {
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x14acu) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline) || !Lufia2DecompIsDecompressSourceByte(cart, address))
        goto finished;
    Lufia2SpanFetch(registers, 0x828883u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, address, high, false), true);
    NativeSpanStep(&span, registers, cpu, cycles, 0x8886u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
test_accumulator_bits_12: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828886u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x89u, 0x0020u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x8888u);
}
branch_equal_18: {
    const bool taken = registers->z;
    const unsigned cycles = taken ? 3u : 2u;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828888u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, cycles, taken ? 0x889eu : 0x888au);
    if (taken)
        goto finished;
    goto finished;
}
call_8288a0_12: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x82888au);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x82888au, 0x20u, 0x8288a0u, false, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
set_accumulator_15: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x82888du, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0009u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x888fu);
}
skip_ahead_15: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x82888fu, 3u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, 3u, 0x889cu);
    goto finished;
}
narrow_accumulator: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x828892u, 2u, span.instructions != 0u);
    interp816_setFlags(registers, interp816_getFlags(registers) | 0x20u);
    NativeSpanStep(&span, registers, cpu, 3u, 0x8894u);
    goto finished;
}
call_8288a0_13: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x828894u);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x828894u, 0x20u, 0x8288a0u, false, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
call_8288cb: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *deadline) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x828897u);
    const int cycles =
        Lufia2DecompRunDirectCallWithWidths(registers, 0x828897u, 0x20u, 0x8288cbu, false, true, false);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
set_accumulator_16: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x82889au, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0001u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x889cu);
    goto finished;
}
finished:
    return CompleteMenuCursorSpan(&span, step_count);
}

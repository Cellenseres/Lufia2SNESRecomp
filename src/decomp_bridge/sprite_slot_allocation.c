#include "sprite_loading_spans.h"

#include "native_rom_control.h"
#include "native_span_support.h"

static bool SpriteAllocationReady(const Interp816 *registers, unsigned step_budget,
    uint32_t first, uint32_t end) {
    return !registers->e && registers->mf && registers->xf &&
        registers->x <= 0xffu && registers->y <= 0xffu &&
        !registers->waiting && !registers->stopped &&
        !registers->nmiWanted && !registers->irqWanted && step_budget &&
        Lufia2DecompFrameRangeQuiet(first, end);
}

int Lufia2DecompRunSpriteAllocationPrepare(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count) {
    if (!SpriteAllocationReady(registers, step_budget, 0x83ab7cu, 0x83ab8au))
        return 0;
    switch (pc) {
    case 0x83ab7cu: case 0x83ab7du: case 0x83ab7fu: case 0x83ab81u: case 0x83ab82u:
    case 0x83ab83u: case 0x83ab85u: case 0x83ab86u: case 0x83ab88u:
        break;
    default: return 0;
    }
    if (!NativeSpanRom(registers, pc, opcode, 0x83ab7cu,
        "\x8b\x85\x54\xa9\x7e\x48\xab\xa2\x00\x9b\x64\x55\x64\x56", 14u))
        return 0;
    const uint16_t request = (uint16_t)(registers->dp + 0x54u);
    const uint16_t start = (uint16_t)(registers->dp + 0x55u);
    const uint16_t cursor = (uint16_t)(registers->dp + 0x56u);
    if (!Lufia2DecompIsWramByte(request) || !Lufia2DecompIsWramByte(start) ||
        !Lufia2DecompIsWramByte(cursor))
        return 0;
    const unsigned direct_cycles = 3u + ((registers->dp & 0xffu) != 0u);
    NativeSpanState span = BeginNativeSpan(cpu, step_budget);
    switch (pc) {
    case 0x83ab7cu: goto save_bank;
    case 0x83ab7du: goto store_request;
    case 0x83ab7fu: goto load_bank;
    case 0x83ab81u: goto push_bank;
    case 0x83ab82u: goto select_bank;
    case 0x83ab83u: goto clear_index;
    case 0x83ab85u: goto clear_run;
    case 0x83ab86u: goto clear_start;
    case 0x83ab88u: goto clear_cursor;
    default: return 0;
    }
save_bank:
    if (!NativeSpanClockAllows(&span, cpu, 3u) || registers->sp < 0x1f01u || registers->sp > 0x1fffu)
        goto finished;
    Lufia2SpanFetch(registers, 0x83ab7cu, 1u, span.instructions != 0u);
    registers->write(registers->mem, registers->sp--, registers->db);
    NativeSpanStep(&span, registers, cpu, 3u, 0xab7du);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
store_request:
    if (!NativeSpanClockAllows(&span, cpu, direct_cycles)) goto finished;
    Lufia2SpanFetch(registers, 0x83ab7du, 2u, span.instructions != 0u);
    registers->write(registers->mem, request, (uint8_t)registers->a);
    NativeSpanStep(&span, registers, cpu, direct_cycles, 0xab7fu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
load_bank:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x83ab7fu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x7eu, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xab81u);
push_bank:
    if (!NativeSpanClockAllows(&span, cpu, 3u) || registers->sp < 0x1f01u || registers->sp > 0x1fffu)
        goto finished;
    Lufia2SpanFetch(registers, 0x83ab81u, 1u, span.instructions != 0u);
    registers->write(registers->mem, registers->sp--, (uint8_t)registers->a);
    NativeSpanStep(&span, registers, cpu, 3u, 0xab82u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
select_bank:
    if (!NativeSpanClockAllows(&span, cpu, 4u) || registers->sp < 0x1f00u || registers->sp > 0x1ffeu)
        goto finished;
    Lufia2SpanFetch(registers, 0x83ab82u, 1u, span.instructions != 0u);
    registers->db = registers->read(registers->mem, ++registers->sp);
    registers->z = registers->db == 0u;
    registers->n = (registers->db & 0x80u) != 0u;
    NativeSpanStep(&span, registers, cpu, 4u, 0xab83u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
clear_index:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x83ab83u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, 0u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xab85u);
clear_run:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x83ab85u, 1u, span.instructions != 0u);
    Lufia2DecompRunTransferOrFlags(registers, 0x9bu);
    NativeSpanStep(&span, registers, cpu, 2u, 0xab86u);
clear_start:
    if (!NativeSpanClockAllows(&span, cpu, direct_cycles)) goto finished;
    Lufia2SpanFetch(registers, 0x83ab86u, 2u, span.instructions != 0u);
    registers->write(registers->mem, start, 0u);
    NativeSpanStep(&span, registers, cpu, direct_cycles, 0xab88u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
clear_cursor:
    if (!NativeSpanClockAllows(&span, cpu, direct_cycles)) goto finished;
    Lufia2SpanFetch(registers, 0x83ab88u, 2u, span.instructions != 0u);
    registers->write(registers->mem, cursor, 0u);
    NativeSpanStep(&span, registers, cpu, direct_cycles, 0xab8au);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
finished:
    return CompleteNativeSpan(&span, step_count);
}

static void SpriteAllocationFinishShift(Interp816 *registers, bool rotate) {
    const uint8_t value = (uint8_t)registers->a;
    const uint8_t result = (uint8_t)((value << 1) | (rotate && registers->c));
    registers->c = (value & 0x80u) != 0u;
    Lufia2DecompApplyOperand(registers, 0xa9u, result, true);
}

int Lufia2DecompRunSpriteAllocationFinish(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count) {
    if (!SpriteAllocationReady(registers, step_budget, 0x83aba5u, 0x83abccu))
        return 0;
    switch (pc) {
    case 0x83aba5u: case 0x83aba6u: case 0x83aba7u: case 0x83aba8u: case 0x83abaau:
    case 0x83abacu: case 0x83abaeu: case 0x83abb1u: case 0x83abb2u: case 0x83abb4u:
    case 0x83abb6u: case 0x83abb7u: case 0x83abb9u: case 0x83abbau: case 0x83abbcu:
    case 0x83abbeu: case 0x83abc0u: case 0x83abc2u: case 0x83abc3u: case 0x83abc4u:
    case 0x83abc6u: case 0x83abc7u: case 0x83abc8u: case 0x83abcau: case 0x83abcbu:
        break;
    default: return 0;
    }
    if (!NativeSpanRom(registers, pc, opcode, 0x83aba5u,
        "\xab\x38\x6b\xa6\x55\xa5\xa7\x09\x80\x9d\x00\xe1\xe8\xc6\x54\xd0\xf8"
        "\xab\xa5\x55\x0a\x85\x55\xa5\x55\x29\xf0\x14\x55\x0a\xeb\xa9\x00"
        "\x2a\xeb\x65\x55\x18\x6b", 39u))
        return 0;
    const bool failure = pc <= 0x83aba7u;
    const bool painting = pc >= 0x83aba8u && pc <= 0x83abb4u;
    const uint32_t bank = (uint32_t)registers->db << 16;
    const uint16_t count = (uint16_t)(registers->dp + 0x54u);
    const uint16_t start = (uint16_t)(registers->dp + 0x55u);
    const uint16_t actor = (uint16_t)(registers->dp + 0xa7u);
    if ((!failure && !Lufia2DecompIsWramByte(start)) ||
        (painting && (!Lufia2DecompIsWramByte(count) || !Lufia2DecompIsWramByte(actor) ||
         !Lufia2DecompIsWramByte(bank + 0xe100u) || !Lufia2DecompIsWramByte(bank + 0xe1ffu))))
        return 0;
    const unsigned direct_cycles = 3u + ((registers->dp & 0xffu) != 0u);
    NativeSpanState span = BeginNativeSpan(cpu, step_budget);
    switch (pc) {
    case 0x83aba5u: case 0x83abb6u: goto pull_bank;
    case 0x83aba6u: goto fail;
    case 0x83aba7u: case 0x83abcbu: goto return_long;
    case 0x83aba8u: goto load_start;
    case 0x83abaau: goto load_actor;
    case 0x83abacu: goto mark_actor;
    case 0x83abaeu: goto write_slot;
    case 0x83abb1u: goto advance_slot;
    case 0x83abb2u: goto consume_slot;
    case 0x83abb4u: goto repeat_slots;
    case 0x83abb7u: goto load_offset;
    case 0x83abb9u: goto double_offset;
    case 0x83abbau: goto store_offset;
    case 0x83abbcu: goto reload_offset;
    case 0x83abbeu: goto mask_high;
    case 0x83abc0u: goto clear_high;
    case 0x83abc2u: goto shift_high;
    case 0x83abc3u: goto exchange_high;
    case 0x83abc4u: goto clear_low;
    case 0x83abc6u: goto rotate_low;
    case 0x83abc7u: goto exchange_low;
    case 0x83abc8u: goto add_low;
    case 0x83abcau: goto succeed;
    default: return 0;
    }
load_start:
    if (!NativeSpanClockAllows(&span, cpu, direct_cycles)) goto finished;
    Lufia2SpanFetch(registers, 0x83aba8u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, registers->read(registers->mem, start), true);
    NativeSpanStep(&span, registers, cpu, direct_cycles, 0xabaau);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
load_actor:
    if (!NativeSpanClockAllows(&span, cpu, direct_cycles)) goto finished;
    Lufia2SpanFetch(registers, 0x83abaau, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, registers->read(registers->mem, actor), true);
    NativeSpanStep(&span, registers, cpu, direct_cycles, 0xabacu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
mark_actor:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x83abacu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x09u, 0x80u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xabaeu);
write_slot:
    if (!NativeSpanClockAllows(&span, cpu, 5u)) goto finished;
    Lufia2SpanFetch(registers, 0x83abaeu, 3u, span.instructions != 0u);
    registers->write(registers->mem, bank + 0xe100u + registers->x, (uint8_t)registers->a);
    NativeSpanStep(&span, registers, cpu, 5u, 0xabb1u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
advance_slot:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x83abb1u, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, (uint8_t)(registers->x + 1u), true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xabb2u);
consume_slot:
    if (!NativeSpanClockAllows(&span, cpu, direct_cycles + 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x83abb2u, 2u, span.instructions != 0u);
    Lufia2DecompModifyWram(registers, 0xc6u, count, (uint16_t)(count + 1u), false);
    NativeSpanStep(&span, registers, cpu, direct_cycles + 2u, 0xabb4u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
repeat_slots:
    {
        const bool repeat = !registers->z;
        const unsigned cycles = repeat ? 3u : 2u;
        if (!NativeSpanClockAllows(&span, cpu, cycles)) goto finished;
        Lufia2SpanFetch(registers, 0x83abb4u, 2u, span.instructions != 0u);
        NativeSpanStep(&span, registers, cpu, cycles, repeat ? 0xabaeu : 0xabb6u);
        if (repeat) {
            if (++span.slots < 8u) goto write_slot;
            goto finished;
        }
    }
pull_bank:
    if (!NativeSpanClockAllows(&span, cpu, 4u) || registers->sp < 0x1f00u || registers->sp > 0x1ffeu)
        goto finished;
    {
        const uint32_t pull_pc = failure ? 0x83aba5u : 0x83abb6u;
        Lufia2SpanFetch(registers, pull_pc, 1u, span.instructions != 0u);
        registers->db = registers->read(registers->mem, ++registers->sp);
        registers->z = registers->db == 0u;
        registers->n = (registers->db & 0x80u) != 0u;
        NativeSpanStep(&span, registers, cpu, 4u, failure ? 0xaba6u : 0xabb7u);
        NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
        if (failure) goto fail;
    }
load_offset:
    if (!NativeSpanClockAllows(&span, cpu, direct_cycles)) goto finished;
    Lufia2SpanFetch(registers, 0x83abb7u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, registers->read(registers->mem, start), true);
    NativeSpanStep(&span, registers, cpu, direct_cycles, 0xabb9u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
double_offset:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x83abb9u, 1u, span.instructions != 0u);
    SpriteAllocationFinishShift(registers, false);
    NativeSpanStep(&span, registers, cpu, 2u, 0xabbau);
store_offset:
    if (!NativeSpanClockAllows(&span, cpu, direct_cycles)) goto finished;
    Lufia2SpanFetch(registers, 0x83abbau, 2u, span.instructions != 0u);
    registers->write(registers->mem, start, (uint8_t)registers->a);
    NativeSpanStep(&span, registers, cpu, direct_cycles, 0xabbcu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
reload_offset:
    if (!NativeSpanClockAllows(&span, cpu, direct_cycles)) goto finished;
    Lufia2SpanFetch(registers, 0x83abbcu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, registers->read(registers->mem, start), true);
    NativeSpanStep(&span, registers, cpu, direct_cycles, 0xabbeu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
mask_high:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x83abbeu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x29u, 0xf0u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xabc0u);
clear_high:
    if (!NativeSpanClockAllows(&span, cpu, direct_cycles + 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x83abc0u, 2u, span.instructions != 0u);
    Lufia2DecompModifyWram(registers, 0x14u, start, (uint16_t)(start + 1u), false);
    NativeSpanStep(&span, registers, cpu, direct_cycles + 2u, 0xabc2u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
shift_high:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x83abc2u, 1u, span.instructions != 0u);
    SpriteAllocationFinishShift(registers, false);
    NativeSpanStep(&span, registers, cpu, 2u, 0xabc3u);
exchange_high:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, 0x83abc3u, 1u, span.instructions != 0u);
    Lufia2DecompRunTransferOrFlags(registers, 0xebu);
    NativeSpanStep(&span, registers, cpu, 3u, 0xabc4u);
clear_low:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x83abc4u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xabc6u);
rotate_low:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x83abc6u, 1u, span.instructions != 0u);
    SpriteAllocationFinishShift(registers, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xabc7u);
exchange_low:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, 0x83abc7u, 1u, span.instructions != 0u);
    Lufia2DecompRunTransferOrFlags(registers, 0xebu);
    NativeSpanStep(&span, registers, cpu, 3u, 0xabc8u);
add_low:
    if (!NativeSpanClockAllows(&span, cpu, direct_cycles)) goto finished;
    Lufia2SpanFetch(registers, 0x83abc8u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x69u, registers->read(registers->mem, start), true);
    NativeSpanStep(&span, registers, cpu, direct_cycles, 0xabcau);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
succeed:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x83abcau, 1u, span.instructions != 0u);
    Lufia2DecompRunTransferOrFlags(registers, 0x18u);
    NativeSpanStep(&span, registers, cpu, 2u, 0xabcbu);
    goto return_long;
fail:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x83aba6u, 1u, span.instructions != 0u);
    Lufia2DecompRunTransferOrFlags(registers, 0x38u);
    NativeSpanStep(&span, registers, cpu, 2u, 0xaba7u);
return_long:
    if (!NativeSpanClockAllows(&span, cpu, 6u) || registers->sp < 0x1f00u || registers->sp > 0x1ffcu)
        goto finished;
    Lufia2SpanFetch(registers, failure ? 0x83aba7u : 0x83abcbu, 1u, span.instructions != 0u);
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

int Lufia2DecompRunSpriteAllocationScan(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count) {
    if (!SpriteAllocationReady(registers, step_budget, 0x83ab8au, 0x83aba5u))
        return 0;
    switch (pc) {
    case 0x83ab8au: case 0x83ab8du: case 0x83ab8fu: case 0x83ab90u: case 0x83ab92u:
    case 0x83ab94u: case 0x83ab95u: case 0x83ab97u: case 0x83ab99u: case 0x83ab9au:
    case 0x83ab9cu: case 0x83ab9eu: case 0x83aba0u: case 0x83aba1u: case 0x83aba3u:
        break;
    default: return 0;
    }
    if (!NativeSpanRom(registers, pc, opcode, 0x83ab8au,
        "\xbd\x00\xe1\xd0\x08\xc8\xc4\x54\xf0\x14\xe8\x80\xf3\xa5\x56\x18"
        "\x65\x54\x85\x56\x85\x55\xaa\xc9\x80\xd0\xe5", 27u))
        return 0;
    const uint32_t bank = (uint32_t)registers->db << 16;
    const uint16_t request = (uint16_t)(registers->dp + 0x54u);
    const uint16_t start = (uint16_t)(registers->dp + 0x55u);
    const uint16_t cursor = (uint16_t)(registers->dp + 0x56u);
    if (!Lufia2DecompIsWramByte(bank + 0xe100u) ||
        !Lufia2DecompIsWramByte(bank + 0xe1ffu) ||
        !Lufia2DecompIsWramByte(request) || !Lufia2DecompIsWramByte(start) ||
        !Lufia2DecompIsWramByte(cursor))
        return 0;
    const unsigned direct_cycles = 3u + ((registers->dp & 0xffu) != 0u);
    NativeSpanState span = BeginNativeSpan(cpu, step_budget);
    switch (pc) {
    case 0x83ab8au: goto load_status;
    case 0x83ab8du: goto branch_status;
    case 0x83ab8fu: goto count_free;
    case 0x83ab90u: goto compare_request;
    case 0x83ab92u: goto branch_found;
    case 0x83ab94u: goto advance_slot;
    case 0x83ab95u: goto repeat_free;
    case 0x83ab97u: goto load_cursor;
    case 0x83ab99u: goto clear_carry;
    case 0x83ab9au: goto advance_cursor;
    case 0x83ab9cu: goto store_cursor;
    case 0x83ab9eu: goto store_start;
    case 0x83aba0u: goto select_group;
    case 0x83aba1u: goto compare_end;
    case 0x83aba3u: goto repeat_group;
    default: return 0;
    }
load_status:
    if (!NativeSpanClockAllows(&span, cpu, 4u)) goto finished;
    Lufia2SpanFetch(registers, 0x83ab8au, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, registers->read(registers->mem, bank + 0xe100u + registers->x), true);
    NativeSpanStep(&span, registers, cpu, 4u, 0xab8du);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
branch_status:
    {
        const bool occupied = !registers->z;
        const unsigned cycles = occupied ? 3u : 2u;
        if (!NativeSpanClockAllows(&span, cpu, cycles)) goto finished;
        Lufia2SpanFetch(registers, 0x83ab8du, 2u, span.instructions != 0u);
        NativeSpanStep(&span, registers, cpu, cycles, occupied ? 0xab97u : 0xab8fu);
        if (occupied) goto load_cursor;
    }
count_free:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x83ab8fu, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa0u, (uint8_t)(registers->y + 1u), true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xab90u);
compare_request:
    if (!NativeSpanClockAllows(&span, cpu, direct_cycles)) goto finished;
    Lufia2SpanFetch(registers, 0x83ab90u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xc0u, registers->read(registers->mem, request), true);
    NativeSpanStep(&span, registers, cpu, direct_cycles, 0xab92u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
branch_found:
    {
        const bool found = registers->z;
        const unsigned cycles = found ? 3u : 2u;
        if (!NativeSpanClockAllows(&span, cpu, cycles)) goto finished;
        Lufia2SpanFetch(registers, 0x83ab92u, 2u, span.instructions != 0u);
        NativeSpanStep(&span, registers, cpu, cycles, found ? 0xaba8u : 0xab94u);
        if (found) goto finished;
    }
advance_slot:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x83ab94u, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, (uint8_t)(registers->x + 1u), true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xab95u);
repeat_free:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, 0x83ab95u, 2u, span.instructions != 0u);
    NativeSpanStep(&span, registers, cpu, 3u, 0xab8au);
    if (++span.slots < 8u) goto load_status;
    goto finished;
load_cursor:
    if (!NativeSpanClockAllows(&span, cpu, direct_cycles)) goto finished;
    Lufia2SpanFetch(registers, 0x83ab97u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, registers->read(registers->mem, cursor), true);
    NativeSpanStep(&span, registers, cpu, direct_cycles, 0xab99u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
clear_carry:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x83ab99u, 1u, span.instructions != 0u);
    registers->c = false;
    NativeSpanStep(&span, registers, cpu, 2u, 0xab9au);
advance_cursor:
    if (!NativeSpanClockAllows(&span, cpu, direct_cycles)) goto finished;
    Lufia2SpanFetch(registers, 0x83ab9au, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x69u, registers->read(registers->mem, request), true);
    NativeSpanStep(&span, registers, cpu, direct_cycles, 0xab9cu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
store_cursor:
    if (!NativeSpanClockAllows(&span, cpu, direct_cycles)) goto finished;
    Lufia2SpanFetch(registers, 0x83ab9cu, 2u, span.instructions != 0u);
    registers->write(registers->mem, cursor, (uint8_t)registers->a);
    NativeSpanStep(&span, registers, cpu, direct_cycles, 0xab9eu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
store_start:
    if (!NativeSpanClockAllows(&span, cpu, direct_cycles)) goto finished;
    Lufia2SpanFetch(registers, 0x83ab9eu, 2u, span.instructions != 0u);
    registers->write(registers->mem, start, (uint8_t)registers->a);
    NativeSpanStep(&span, registers, cpu, direct_cycles, 0xaba0u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
select_group:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x83aba0u, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, (uint8_t)registers->a, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xaba1u);
compare_end:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x83aba1u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xc9u, 0x80u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xaba3u);
repeat_group:
    {
        const bool repeat = !registers->z;
        const unsigned cycles = repeat ? 3u : 2u;
        if (!NativeSpanClockAllows(&span, cpu, cycles)) goto finished;
        Lufia2SpanFetch(registers, 0x83aba3u, 2u, span.instructions != 0u);
        NativeSpanStep(&span, registers, cpu, cycles, repeat ? 0xab8au : 0xaba5u);
        if (repeat && ++span.slots < 8u) goto load_status;
    }
finished:
    return CompleteNativeSpan(&span, step_count);
}

#include "menu_raster_spans.h"

#include "native_span_support.h"

int Lufia2DecompRunMenuGridFrame(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count) {
    if (pc < 0x828069u || pc > 0x8280a4u || registers->e || registers->xf || registers->dp ||
        !step_budget || registers->waiting || registers->stopped ||
        registers->nmiWanted || registers->irqWanted ||
        !Lufia2DecompFrameRangeQuiet(0x828069u, 0x8280a5u))
        return 0;
    if (pc != 0x828069u && pc != 0x8280a4u && registers->mf != (pc >= 0x82809du))
        return 0;
    if (!NativeSpanRom(registers, pc, opcode, 0x828069u,
            "\xc2\x20\xa9\x10\x0c\x18\x6d\x5e\x15\x85\x5a\x64\x54\xa2\x08\x00\x86\x65\xa2\x08"
            "\x00\x86\x63\x20\xa5\x80\xa5\x54\x18\x69\x08\x00\x85\x54\xc6\x63\xd0\xf1\xa5\x54"
            "\x18\x69\xc0\x00\x85\x54\xc6\x65\xd0\xe0\xe2\x20\xa9\x20\x85\x74\x20\xc2\x93\x60", 60u))
        return 0;
    const uint32_t bank = (uint32_t)registers->db << 16;
    NativeSpanState span = {.budget = BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline), .steps = step_budget};
    switch (pc) {
    case 0x828069u: goto widen;
    case 0x82806bu: goto load_base_tile;
    case 0x82806eu: goto clear_tile_carry;
    case 0x82806fu: goto add_tile_offset;
    case 0x828072u: goto store_tile;
    case 0x828074u: goto clear_position;
    case 0x828076u: goto load_rows;
    case 0x828079u: goto store_rows;
    case 0x82807bu: goto load_columns;
    case 0x82807eu: goto store_columns;
    case 0x828080u: goto call_tile_block;
    case 0x828083u: goto load_position;
    case 0x828085u: goto clear_column_carry;
    case 0x828086u: goto advance_column;
    case 0x828089u: goto store_column;
    case 0x82808bu: goto count_columns;
    case 0x82808du: goto repeat_column;
    case 0x82808fu: goto load_row_position;
    case 0x828091u: goto clear_row_carry;
    case 0x828092u: goto advance_row;
    case 0x828095u: goto store_row;
    case 0x828097u: goto count_rows;
    case 0x828099u: goto repeat_row;
    case 0x82809bu: goto narrow;
    case 0x82809du: goto load_redraw;
    case 0x82809fu: goto store_redraw;
    case 0x8280a1u: goto wait_for_redraw;
    case 0x8280a4u: goto return_short;
    default: return 0;
    }
widen:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, 0x828069u, 2u, span.instructions != 0u);
    registers->mf = false;
    NativeSpanStep(&span, registers, cpu, 3u, 0x806bu);
load_base_tile:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, 0x82806bu, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0c10u, false);
    NativeSpanStep(&span, registers, cpu, 3u, 0x806eu);
clear_tile_carry:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x82806eu, 1u, span.instructions != 0u);
    registers->c = false;
    NativeSpanStep(&span, registers, cpu, 2u, 0x806fu);
add_tile_offset:
    if (!NativeSpanClockAllows(&span, cpu, 5u) ||
        !Lufia2DecompIsWramByte(bank + 0x155eu) || !Lufia2DecompIsWramByte(bank + 0x155fu)) goto finished;
    Lufia2SpanFetch(registers, 0x82806fu, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x69u, Lufia2DecompReadData(registers, bank + 0x155eu, bank + 0x155fu, true), false);
    NativeSpanStep(&span, registers, cpu, 5u, 0x8072u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
store_tile:
    if (!NativeSpanClockAllows(&span, cpu, 4u)) goto finished;
    Lufia2SpanFetch(registers, 0x828072u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, 0x5au, 0x5bu, registers->a, true);
    NativeSpanStep(&span, registers, cpu, 4u, 0x8074u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
clear_position:
    if (!NativeSpanClockAllows(&span, cpu, 4u)) goto finished;
    Lufia2SpanFetch(registers, 0x828074u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, 0x54u, 0x55u, 0u, true);
    NativeSpanStep(&span, registers, cpu, 4u, 0x8076u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
load_rows:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, 0x828076u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, 8u, false);
    NativeSpanStep(&span, registers, cpu, 3u, 0x8079u);
store_rows:
    if (!NativeSpanClockAllows(&span, cpu, 4u)) goto finished;
    Lufia2SpanFetch(registers, 0x828079u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, 0x65u, 0x66u, registers->x, true);
    NativeSpanStep(&span, registers, cpu, 4u, 0x807bu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
load_columns:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, 0x82807bu, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, 8u, false);
    NativeSpanStep(&span, registers, cpu, 3u, 0x807eu);
store_columns:
    if (!NativeSpanClockAllows(&span, cpu, 4u)) goto finished;
    Lufia2SpanFetch(registers, 0x82807eu, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, 0x63u, 0x64u, registers->x, true);
    NativeSpanStep(&span, registers, cpu, 4u, 0x8080u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
call_tile_block:
    if (!NativeSpanClockAllows(&span, cpu, 6u) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    {
        if (span.instructions) Lufia2SpanProbeOpcode(registers, 0x828080u);
        const int cycles = Lufia2DecompRunDirectCallWithWidths(registers, 0x828080u, 0x20u,
            0x8280a5u, false, false, false);
        if (!cycles) goto finished;
        NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
        NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    }
    goto finished;
load_position:
    if (!NativeSpanClockAllows(&span, cpu, 4u)) goto finished;
    Lufia2SpanFetch(registers, 0x828083u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, 0x54u, 0x55u, true), false);
    NativeSpanStep(&span, registers, cpu, 4u, 0x8085u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
clear_column_carry:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x828085u, 1u, span.instructions != 0u);
    registers->c = false;
    NativeSpanStep(&span, registers, cpu, 2u, 0x8086u);
advance_column:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, 0x828086u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x69u, 8u, false);
    NativeSpanStep(&span, registers, cpu, 3u, 0x8089u);
store_column:
    if (!NativeSpanClockAllows(&span, cpu, 4u)) goto finished;
    Lufia2SpanFetch(registers, 0x828089u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, 0x54u, 0x55u, registers->a, true);
    NativeSpanStep(&span, registers, cpu, 4u, 0x808bu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
count_columns:
    if (!NativeSpanClockAllows(&span, cpu, 7u)) goto finished;
    Lufia2SpanFetch(registers, 0x82808bu, 2u, span.instructions != 0u);
    Lufia2DecompModifyWram(registers, 0xc6u, 0x63u, 0x64u, true);
    NativeSpanStep(&span, registers, cpu, 7u, 0x808du);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
repeat_column:
    {
        const bool repeat = !registers->z;
        const unsigned cycles = repeat ? 3u : 2u;
        if (!NativeSpanClockAllows(&span, cpu, cycles)) goto finished;
        Lufia2SpanFetch(registers, 0x82808du, 2u, span.instructions != 0u);
        NativeSpanStep(&span, registers, cpu, cycles, repeat ? 0x8080u : 0x808fu);
        if (repeat) goto call_tile_block;
    }
load_row_position:
    if (!NativeSpanClockAllows(&span, cpu, 4u)) goto finished;
    Lufia2SpanFetch(registers, 0x82808fu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, 0x54u, 0x55u, true), false);
    NativeSpanStep(&span, registers, cpu, 4u, 0x8091u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
clear_row_carry:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x828091u, 1u, span.instructions != 0u);
    registers->c = false;
    NativeSpanStep(&span, registers, cpu, 2u, 0x8092u);
advance_row:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, 0x828092u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x69u, 0xc0u, false);
    NativeSpanStep(&span, registers, cpu, 3u, 0x8095u);
store_row:
    if (!NativeSpanClockAllows(&span, cpu, 4u)) goto finished;
    Lufia2SpanFetch(registers, 0x828095u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, 0x54u, 0x55u, registers->a, true);
    NativeSpanStep(&span, registers, cpu, 4u, 0x8097u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
count_rows:
    if (!NativeSpanClockAllows(&span, cpu, 7u)) goto finished;
    Lufia2SpanFetch(registers, 0x828097u, 2u, span.instructions != 0u);
    Lufia2DecompModifyWram(registers, 0xc6u, 0x65u, 0x66u, true);
    NativeSpanStep(&span, registers, cpu, 7u, 0x8099u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
repeat_row:
    {
        const bool repeat = !registers->z;
        const unsigned cycles = repeat ? 3u : 2u;
        if (!NativeSpanClockAllows(&span, cpu, cycles)) goto finished;
        Lufia2SpanFetch(registers, 0x828099u, 2u, span.instructions != 0u);
        NativeSpanStep(&span, registers, cpu, cycles, repeat ? 0x807bu : 0x809bu);
        if (repeat) goto load_columns;
    }
narrow:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, 0x82809bu, 2u, span.instructions != 0u);
    registers->mf = true;
    NativeSpanStep(&span, registers, cpu, 3u, 0x809du);
load_redraw:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x82809du, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x20u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x809fu);
store_redraw:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, 0x82809fu, 2u, span.instructions != 0u);
    registers->write(registers->mem, 0x74u, (uint8_t)registers->a);
    NativeSpanStep(&span, registers, cpu, 3u, 0x80a1u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
wait_for_redraw:
    if (!NativeSpanClockAllows(&span, cpu, 6u) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    {
        if (span.instructions) Lufia2SpanProbeOpcode(registers, 0x8280a1u);
        const int cycles = Lufia2DecompRunDirectCallWithWidths(registers, 0x8280a1u, 0x20u,
            0x8293c2u, false, true, false);
        if (!cycles) goto finished;
        NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
        NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    }
    goto finished;
return_short:
    NativeSpanFinishNearReturn(&span, registers, cpu, 0x8280a4u, &dynamic_epoch, &write_epoch);
finished:
    return CompleteNativeSpan(&span, step_count);
}

int Lufia2DecompRunMenuImageCopyFrame(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count) {
    if (pc < 0x868ff6u || pc > 0x869021u || registers->e || registers->xf || registers->dp ||
        !step_budget || registers->waiting || registers->stopped ||
        registers->nmiWanted || registers->irqWanted ||
        !Lufia2DecompFrameRangeQuiet(0x868ff6u, 0x869022u))
        return 0;
    if (pc != 0x868ff6u && pc != 0x869008u &&
        registers->mf != (pc < 0x869008u || (pc >= 0x869009u && pc <= 0x869013u) || pc == 0x869021u))
        return 0;
    if (!NativeSpanRom(registers, pc, opcode, 0x868ff6u,
            "\xe2\x20\x8b\x20\x09\x90\xe6\x09\xe6\x0c\xe6\x0c\x20\x09\x90\xab\xc2\x20\x60"
            "\xa9\x7e\x8d\x7e\x05\xa5\x1b\x8d\x7f\x05\xc2\x20\xa6\x08\xa4\x0b\xa9\xff\x00"
            "\x20\x7d\x05\xe2\x20\x60", 44u))
        return 0;
    NativeSpanState span = {.budget = BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline), .steps = step_budget};
    switch (pc) {
    case 0x868ff6u: goto narrow_block;
    case 0x868ff8u: goto save_bank;
    case 0x868ff9u: goto call_first_row;
    case 0x868ffcu: goto advance_source;
    case 0x868ffeu: goto advance_target;
    case 0x869000u: goto advance_target_again;
    case 0x869002u: goto call_second_row;
    case 0x869005u: goto restore_bank;
    case 0x869006u: goto widen_block;
    case 0x869008u: goto return_block;
    case 0x869009u: goto load_destination_bank;
    case 0x86900bu: goto store_destination_bank;
    case 0x86900eu: goto load_source_bank;
    case 0x869010u: goto store_source_bank;
    case 0x869013u: goto widen_row;
    case 0x869015u: goto load_source;
    case 0x869017u: goto load_target;
    case 0x869019u: goto load_count;
    case 0x86901cu: goto call_move;
    case 0x86901fu: goto narrow_row;
    case 0x869021u: goto return_row;
    default: return 0;
    }
narrow_block:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, 0x868ff6u, 2u, span.instructions != 0u);
    registers->mf = true;
    NativeSpanStep(&span, registers, cpu, 3u, 0x8ff8u);
save_bank:
    if (!NativeSpanClockAllows(&span, cpu, 3u) || registers->sp < 0x1f01u || registers->sp > 0x1fffu)
        goto finished;
    Lufia2SpanFetch(registers, 0x868ff8u, 1u, span.instructions != 0u);
    registers->write(registers->mem, registers->sp--, registers->db);
    NativeSpanStep(&span, registers, cpu, 3u, 0x8ff9u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
call_first_row:
    pc = 0x868ff9u;
    goto call_row;
advance_source:
    if (!NativeSpanClockAllows(&span, cpu, 5u)) goto finished;
    Lufia2SpanFetch(registers, 0x868ffcu, 2u, span.instructions != 0u);
    Lufia2DecompModifyWram(registers, 0xe6u, 0x09u, 0x0au, false);
    NativeSpanStep(&span, registers, cpu, 5u, 0x8ffeu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
advance_target:
    if (!NativeSpanClockAllows(&span, cpu, 5u)) goto finished;
    Lufia2SpanFetch(registers, 0x868ffeu, 2u, span.instructions != 0u);
    Lufia2DecompModifyWram(registers, 0xe6u, 0x0cu, 0x0du, false);
    NativeSpanStep(&span, registers, cpu, 5u, 0x9000u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
advance_target_again:
    if (!NativeSpanClockAllows(&span, cpu, 5u)) goto finished;
    Lufia2SpanFetch(registers, 0x869000u, 2u, span.instructions != 0u);
    Lufia2DecompModifyWram(registers, 0xe6u, 0x0cu, 0x0du, false);
    NativeSpanStep(&span, registers, cpu, 5u, 0x9002u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
call_second_row:
    pc = 0x869002u;
call_row:
    if (!NativeSpanClockAllows(&span, cpu, 6u) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    {
        if (span.instructions) Lufia2SpanProbeOpcode(registers, pc);
        const int cycles = Lufia2DecompRunDirectCallWithWidths(registers, pc, 0x20u,
            0x869009u, false, true, false);
        if (!cycles) goto finished;
        NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
        NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    }
    goto finished;
restore_bank:
    if (!NativeSpanClockAllows(&span, cpu, 4u) || registers->sp < 0x1f00u || registers->sp > 0x1ffeu)
        goto finished;
    Lufia2SpanFetch(registers, 0x869005u, 1u, span.instructions != 0u);
    registers->db = registers->read(registers->mem, ++registers->sp);
    registers->z = registers->db == 0u;
    registers->n = (registers->db & 0x80u) != 0u;
    NativeSpanStep(&span, registers, cpu, 4u, 0x9006u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
widen_block:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, 0x869006u, 2u, span.instructions != 0u);
    registers->mf = false;
    NativeSpanStep(&span, registers, cpu, 3u, 0x9008u);
return_block:
    pc = 0x869008u;
    goto return_short;
load_destination_bank:
    if (!NativeSpanClockAllows(&span, cpu, 2u)) goto finished;
    Lufia2SpanFetch(registers, 0x869009u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x7eu, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0x900bu);
store_destination_bank:
    {
        const uint32_t address = ((uint32_t)registers->db << 16) | 0x057eu;
        if (!NativeSpanClockAllows(&span, cpu, 4u) || !Lufia2DecompIsWramByte(address)) goto finished;
        Lufia2SpanFetch(registers, 0x86900bu, 3u, span.instructions != 0u);
        registers->write(registers->mem, address, (uint8_t)registers->a);
        NativeSpanStep(&span, registers, cpu, 4u, 0x900eu);
        NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    }
load_source_bank:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, 0x86900eu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, registers->read(registers->mem, 0x1bu), true);
    NativeSpanStep(&span, registers, cpu, 3u, 0x9010u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
store_source_bank:
    {
        const uint32_t address = ((uint32_t)registers->db << 16) | 0x057fu;
        if (!NativeSpanClockAllows(&span, cpu, 4u) || !Lufia2DecompIsWramByte(address)) goto finished;
        Lufia2SpanFetch(registers, 0x869010u, 3u, span.instructions != 0u);
        registers->write(registers->mem, address, (uint8_t)registers->a);
        NativeSpanStep(&span, registers, cpu, 4u, 0x9013u);
        NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    }
widen_row:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, 0x869013u, 2u, span.instructions != 0u);
    registers->mf = false;
    NativeSpanStep(&span, registers, cpu, 3u, 0x9015u);
load_source:
    if (!NativeSpanClockAllows(&span, cpu, 4u)) goto finished;
    Lufia2SpanFetch(registers, 0x869015u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, Lufia2DecompReadData(registers, 0x08u, 0x09u, true), false);
    NativeSpanStep(&span, registers, cpu, 4u, 0x9017u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
load_target:
    if (!NativeSpanClockAllows(&span, cpu, 4u)) goto finished;
    Lufia2SpanFetch(registers, 0x869017u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa0u, Lufia2DecompReadData(registers, 0x0bu, 0x0cu, true), false);
    NativeSpanStep(&span, registers, cpu, 4u, 0x9019u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
load_count:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, 0x869019u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x00ffu, false);
    NativeSpanStep(&span, registers, cpu, 3u, 0x901cu);
call_move:
    if (!NativeSpanClockAllows(&span, cpu, 6u) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    {
        if (span.instructions) Lufia2SpanProbeOpcode(registers, 0x86901cu);
        const int cycles = Lufia2DecompRunDirectCallWithWidths(registers, 0x86901cu, 0x20u,
            0x86057du, false, false, false);
        if (!cycles) goto finished;
        NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
        NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    }
    goto finished;
narrow_row:
    if (!NativeSpanClockAllows(&span, cpu, 3u)) goto finished;
    Lufia2SpanFetch(registers, 0x86901fu, 2u, span.instructions != 0u);
    registers->mf = true;
    NativeSpanStep(&span, registers, cpu, 3u, 0x9021u);
return_row:
    pc = 0x869021u;
return_short:
    NativeSpanFinishNearReturn(&span, registers, cpu, pc, &dynamic_epoch, &write_epoch);
finished:
    return CompleteNativeSpan(&span, step_count);
}

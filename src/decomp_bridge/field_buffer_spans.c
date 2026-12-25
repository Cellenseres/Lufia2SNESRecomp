#include "field_memory_spans.h"

#include "native_span_support.h"
#include "field_graphics_span_support.h"
#include "rom_code_guard.h"

#if defined(_MSC_VER)
__declspec(noinline)
#elif defined(__GNUC__)
__attribute__((noinline))
#endif
int Lufia2DecompRunFieldFixedGraphicsSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
                                                 uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
                                                 unsigned step_budget, long *step_count) {
    uint32_t end_pc;
    if (pc >= 0x83b007u && pc < 0x83b036u) {
        end_pc = 0x83b036u;
    } else if (pc >= 0x83b036u && pc < 0x83b05cu) {
        end_pc = 0x83b05cu;
    } else if (pc >= 0x83b05cu && pc < 0x83b062u) {
        end_pc = 0x83b062u;
    } else
        return 0;
    const bool dynamic_widths = (pc <= 0x83b00cu || pc >= 0x83b05cu);
    const bool byte_accumulator = true;
    const bool byte_index = false;
    const bool changes_accumulator = pc == 0x83b00cu;
    const bool changes_index = pc == 0x83b00eu;
    if (!cpu || !cpu->ram || registers->e || !step_budget || registers->waiting || registers->stopped ||
        registers->nmiWanted || registers->irqWanted ||
        (registers->xf && (registers->x > 0xffu || registers->y > 0xffu)) ||
        (!dynamic_widths && ((!changes_accumulator && registers->mf != byte_accumulator) ||
                             (!changes_index && registers->xf != byte_index))) ||
        (pc + 1u < end_pc && !Lufia2DecompFrameRangeQuiet(pc + 1u, end_pc)))
        return 0;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 1u, &offset);
    if (pc >= 0x83b007u && pc < 0x83b062u) {
        const unsigned delta = pc - 0x83b007u;
        if (!cart || offset < delta)
            return 0;
        const unsigned first = offset - delta;
        if (cart->romSize < first + 91u ||
            Lufia2CodeDiffers(cart, first,
                "\x48\xda\x5a\x8b\x08\xe2\x20\xc2\x10\xa9\x01\x8d\x00\x43\xa2\x00\x85\x8e\x02\x43\xa9\x9f\x8d"
                "\x04\x43\xa2\x00\x10\x8e\x05\x43\xa9\x18\x8d\x01\x43\xa2\x00\x10\x8e\x16\x21\xa9\x01\x8d\x0b"
                "\x42\xa9\x01\x8d\x00\x43\xa2\xfc\xe2\x8e\x02\x43\xa9\xa5\x8d\x04\x43\xa2\x00\x03\x8e\x05\x43"
                "\xa9\x18\x8d\x01\x43\xa2\x80\x16\x8e\x16\x21\xa9\x01\x8d\x0b\x42\x28\xab\x7a\xfa\x68\x6b",
                91u))
            return 0;
    } else
        return 0;
    NativeSpanState span = {BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline), step_budget, 0, 0, 0, 0};
    switch (pc) {
    case 0x83b007u: goto graphics_save_accumulator;
    case 0x83b008u: goto graphics_save_x;
    case 0x83b009u: goto graphics_save_y;
    case 0x83b00au: goto graphics_save_bank;
    case 0x83b00bu: goto graphics_save_status;
    case 0x83b00cu: goto graphics_narrow_accumulator;
    case 0x83b00eu: goto graphics_widen_index;
    case 0x83b010u: goto graphics_first_dma_mode;
    case 0x83b012u: goto graphics_set_first_dma_mode;
    case 0x83b015u: goto graphics_first_source_offset;
    case 0x83b018u: goto graphics_set_first_source_offset;
    case 0x83b01bu: goto graphics_first_source_bank;
    case 0x83b01du: goto graphics_set_first_source_bank;
    case 0x83b020u: goto graphics_first_transfer_size;
    case 0x83b023u: goto graphics_set_first_transfer_size;
    case 0x83b026u: goto graphics_first_dma_port;
    case 0x83b028u: goto graphics_set_first_dma_port;
    case 0x83b02bu: goto graphics_first_vram_target;
    case 0x83b02eu: goto graphics_set_first_vram_target;
    case 0x83b031u: goto graphics_first_dma_mask;
    case 0x83b033u: goto graphics_start_first_dma;
    case 0x83b036u: goto graphics_second_dma_mode;
    case 0x83b038u: goto graphics_set_second_dma_mode;
    case 0x83b03bu: goto graphics_second_source_offset;
    case 0x83b03eu: goto graphics_set_second_source_offset;
    case 0x83b041u: goto graphics_second_source_bank;
    case 0x83b043u: goto graphics_set_second_source_bank;
    case 0x83b046u: goto graphics_second_transfer_size;
    case 0x83b049u: goto graphics_set_second_transfer_size;
    case 0x83b04cu: goto graphics_second_dma_port;
    case 0x83b04eu: goto graphics_set_second_dma_port;
    case 0x83b051u: goto graphics_second_vram_target;
    case 0x83b054u: goto graphics_set_second_vram_target;
    case 0x83b057u: goto graphics_second_dma_mask;
    case 0x83b059u: goto graphics_start_second_dma;
    case 0x83b05cu: goto graphics_restore_status;
    case 0x83b05du: goto graphics_restore_bank;
    case 0x83b05eu: goto graphics_restore_y;
    case 0x83b05fu: goto graphics_restore_x;
    case 0x83b060u: goto graphics_restore_accumulator;
    case 0x83b061u: goto graphics_return_graphics;
    default: return 0;
    }
graphics_save_accumulator: {
    const bool wide = !registers->mf;
    const unsigned cycles = 3u + wide;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) || registers->sp < 0x1f01u + wide || registers->sp > 0x1fffu)
        goto finished;
    Lufia2SpanFetch(registers, 0x83b007u, 1u, span.instructions != 0u);
    const uint16_t value = registers->a;
    if (wide) {
        registers->write(registers->mem, registers->sp, (uint8_t)(value >> 8));
        --registers->sp;
    }
    registers->write(registers->mem, registers->sp, (uint8_t)value);
    --registers->sp;
    NativeSpanStep(&span, registers, cpu, cycles, 0xb008u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
graphics_save_x: {
    const bool wide = !registers->xf;
    const unsigned cycles = 3u + wide;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) || registers->sp < 0x1f01u + wide || registers->sp > 0x1fffu)
        goto finished;
    Lufia2SpanFetch(registers, 0x83b008u, 1u, span.instructions != 0u);
    const uint16_t value = registers->x;
    if (wide) {
        registers->write(registers->mem, registers->sp, (uint8_t)(value >> 8));
        --registers->sp;
    }
    registers->write(registers->mem, registers->sp, (uint8_t)value);
    --registers->sp;
    NativeSpanStep(&span, registers, cpu, cycles, 0xb009u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
graphics_save_y: {
    const bool wide = !registers->xf;
    const unsigned cycles = 3u + wide;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) || registers->sp < 0x1f01u + wide || registers->sp > 0x1fffu)
        goto finished;
    Lufia2SpanFetch(registers, 0x83b009u, 1u, span.instructions != 0u);
    const uint16_t value = registers->y;
    if (wide) {
        registers->write(registers->mem, registers->sp, (uint8_t)(value >> 8));
        --registers->sp;
    }
    registers->write(registers->mem, registers->sp, (uint8_t)value);
    --registers->sp;
    NativeSpanStep(&span, registers, cpu, cycles, 0xb00au);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
graphics_save_bank: {
    const bool wide = false;
    const unsigned cycles = 3u + wide;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) || registers->sp < 0x1f01u + wide || registers->sp > 0x1fffu)
        goto finished;
    Lufia2SpanFetch(registers, 0x83b00au, 1u, span.instructions != 0u);
    const uint16_t value = registers->db;
    if (wide) {
        registers->write(registers->mem, registers->sp, (uint8_t)(value >> 8));
        --registers->sp;
    }
    registers->write(registers->mem, registers->sp, (uint8_t)value);
    --registers->sp;
    NativeSpanStep(&span, registers, cpu, cycles, 0xb00bu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
graphics_save_status: {
    const bool wide = false;
    const unsigned cycles = 3u + wide;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) || registers->sp < 0x1f01u + wide || registers->sp > 0x1fffu)
        goto finished;
    Lufia2SpanFetch(registers, 0x83b00bu, 1u, span.instructions != 0u);
    const uint16_t value = interp816_getFlags(registers);
    if (wide) {
        registers->write(registers->mem, registers->sp, (uint8_t)(value >> 8));
        --registers->sp;
    }
    registers->write(registers->mem, registers->sp, (uint8_t)value);
    --registers->sp;
    NativeSpanStep(&span, registers, cpu, cycles, 0xb00cu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
graphics_narrow_accumulator: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b00cu, 2u, span.instructions != 0u);
    interp816_setFlags(registers, interp816_getFlags(registers) | 0x20u);
    NativeSpanStep(&span, registers, cpu, 3u, 0xb00eu);
}
graphics_widen_index: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b00eu, 2u, span.instructions != 0u);
    interp816_setFlags(registers, interp816_getFlags(registers) & ~0x10u);
    NativeSpanStep(&span, registers, cpu, 3u, 0xb010u);
}
graphics_first_dma_mode: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b010u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0001u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xb012u);
}
graphics_set_first_dma_mode: {
    const bool wide = false;
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x4300u) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + wide;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) ||
        !(Lufia2DecompIsFieldDisplayWriteByte(address, true) &&
          (!wide || Lufia2DecompIsFieldDisplayWriteByte(high, true))))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b012u, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, wide);
    NativeSpanStep(&span, registers, cpu, cycles, 0xb015u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
graphics_first_source_offset: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b015u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, 0x8500u, false);
    NativeSpanStep(&span, registers, cpu, 3u, 0xb018u);
}
graphics_set_first_source_offset: {
    const bool wide = true;
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x4302u) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + wide;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) ||
        !(Lufia2DecompIsFieldDisplayWriteByte(address, true) &&
          (!wide || Lufia2DecompIsFieldDisplayWriteByte(high, true))))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b018u, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->x, wide);
    NativeSpanStep(&span, registers, cpu, cycles, 0xb01bu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
graphics_first_source_bank: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b01bu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x009fu, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xb01du);
}
graphics_set_first_source_bank: {
    const bool wide = false;
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x4304u) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + wide;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) ||
        !(Lufia2DecompIsFieldDisplayWriteByte(address, true) &&
          (!wide || Lufia2DecompIsFieldDisplayWriteByte(high, true))))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b01du, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, wide);
    NativeSpanStep(&span, registers, cpu, cycles, 0xb020u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
graphics_first_transfer_size: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b020u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, 0x1000u, false);
    NativeSpanStep(&span, registers, cpu, 3u, 0xb023u);
}
graphics_set_first_transfer_size: {
    const bool wide = true;
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x4305u) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + wide;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) ||
        !(Lufia2DecompIsFieldDisplayWriteByte(address, true) &&
          (!wide || Lufia2DecompIsFieldDisplayWriteByte(high, true))))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b023u, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->x, wide);
    NativeSpanStep(&span, registers, cpu, cycles, 0xb026u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
graphics_first_dma_port: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b026u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0018u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xb028u);
}
graphics_set_first_dma_port: {
    const bool wide = false;
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x4301u) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + wide;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) ||
        !(Lufia2DecompIsFieldDisplayWriteByte(address, true) &&
          (!wide || Lufia2DecompIsFieldDisplayWriteByte(high, true))))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b028u, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, wide);
    NativeSpanStep(&span, registers, cpu, cycles, 0xb02bu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
graphics_first_vram_target: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b02bu, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, 0x1000u, false);
    NativeSpanStep(&span, registers, cpu, 3u, 0xb02eu);
}
graphics_set_first_vram_target: {
    const bool wide = true;
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x2116u) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + wide;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) ||
        !(Lufia2DecompIsFieldDisplayWriteByte(address, true) &&
          (!wide || Lufia2DecompIsFieldDisplayWriteByte(high, true))))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b02eu, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->x, wide);
    NativeSpanStep(&span, registers, cpu, cycles, 0xb031u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
graphics_first_dma_mask: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b031u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0001u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xb033u);
}
graphics_start_first_dma: {
    const bool wide = false;
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x420bu) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + wide;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) ||
        !(Lufia2DecompIsFieldDisplayWriteByte(address, true) &&
          (!wide || Lufia2DecompIsFieldDisplayWriteByte(high, true))))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b033u, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, wide);
    NativeSpanStep(&span, registers, cpu, cycles, 0xb036u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
graphics_second_dma_mode: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b036u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0001u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xb038u);
}
graphics_set_second_dma_mode: {
    const bool wide = false;
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x4300u) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + wide;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) ||
        !(Lufia2DecompIsFieldDisplayWriteByte(address, true) &&
          (!wide || Lufia2DecompIsFieldDisplayWriteByte(high, true))))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b038u, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, wide);
    NativeSpanStep(&span, registers, cpu, cycles, 0xb03bu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
graphics_second_source_offset: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b03bu, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, 0xe2fcu, false);
    NativeSpanStep(&span, registers, cpu, 3u, 0xb03eu);
}
graphics_set_second_source_offset: {
    const bool wide = true;
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x4302u) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + wide;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) ||
        !(Lufia2DecompIsFieldDisplayWriteByte(address, true) &&
          (!wide || Lufia2DecompIsFieldDisplayWriteByte(high, true))))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b03eu, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->x, wide);
    NativeSpanStep(&span, registers, cpu, cycles, 0xb041u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
graphics_second_source_bank: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b041u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x00a5u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xb043u);
}
graphics_set_second_source_bank: {
    const bool wide = false;
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x4304u) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + wide;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) ||
        !(Lufia2DecompIsFieldDisplayWriteByte(address, true) &&
          (!wide || Lufia2DecompIsFieldDisplayWriteByte(high, true))))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b043u, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, wide);
    NativeSpanStep(&span, registers, cpu, cycles, 0xb046u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
graphics_second_transfer_size: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b046u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, 0x0300u, false);
    NativeSpanStep(&span, registers, cpu, 3u, 0xb049u);
}
graphics_set_second_transfer_size: {
    const bool wide = true;
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x4305u) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + wide;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) ||
        !(Lufia2DecompIsFieldDisplayWriteByte(address, true) &&
          (!wide || Lufia2DecompIsFieldDisplayWriteByte(high, true))))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b049u, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->x, wide);
    NativeSpanStep(&span, registers, cpu, cycles, 0xb04cu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
graphics_second_dma_port: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b04cu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0018u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xb04eu);
}
graphics_set_second_dma_port: {
    const bool wide = false;
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x4301u) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + wide;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) ||
        !(Lufia2DecompIsFieldDisplayWriteByte(address, true) &&
          (!wide || Lufia2DecompIsFieldDisplayWriteByte(high, true))))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b04eu, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, wide);
    NativeSpanStep(&span, registers, cpu, cycles, 0xb051u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
graphics_second_vram_target: {
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b051u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, 0x1680u, false);
    NativeSpanStep(&span, registers, cpu, 3u, 0xb054u);
}
graphics_set_second_vram_target: {
    const bool wide = true;
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x2116u) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + wide;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) ||
        !(Lufia2DecompIsFieldDisplayWriteByte(address, true) &&
          (!wide || Lufia2DecompIsFieldDisplayWriteByte(high, true))))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b054u, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->x, wide);
    NativeSpanStep(&span, registers, cpu, cycles, 0xb057u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
graphics_second_dma_mask: {
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b057u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x0001u, true);
    NativeSpanStep(&span, registers, cpu, 2u, 0xb059u);
}
graphics_start_second_dma: {
    const bool wide = false;
    const uint32_t address = (((uint32_t)registers->db << 16) + 0x420bu) & 0xffffffu;
    const uint32_t high = (address + 1u) & 0xffffffu;
    const unsigned cycles = 4u + wide;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) ||
        !(Lufia2DecompIsFieldDisplayWriteByte(address, true) &&
          (!wide || Lufia2DecompIsFieldDisplayWriteByte(high, true))))
        goto finished;
    Lufia2SpanFetch(registers, 0x83b059u, 3u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, address, high, registers->a, wide);
    NativeSpanStep(&span, registers, cpu, cycles, 0xb05cu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
graphics_restore_status: {
    const bool wide = false;
    const unsigned cycles = 4u + wide;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) || registers->sp < 0x1f00u || registers->sp > 0x1ffeu - wide)
        goto finished;
    Lufia2SpanFetch(registers, 0x83b05cu, 1u, span.instructions != 0u);
    uint16_t value = registers->read(registers->mem, ++registers->sp);
    if (wide)
        value |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
    interp816_setFlags(registers, (uint8_t)value);
    NativeSpanStep(&span, registers, cpu, cycles, 0xb05du);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
graphics_restore_bank: {
    const bool wide = false;
    const unsigned cycles = 4u + wide;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) || registers->sp < 0x1f00u || registers->sp > 0x1ffeu - wide)
        goto finished;
    Lufia2SpanFetch(registers, 0x83b05du, 1u, span.instructions != 0u);
    uint16_t value = registers->read(registers->mem, ++registers->sp);
    if (wide)
        value |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
    registers->db = value;
    registers->z = value == 0u;
    registers->n = (value & 0x80u) != 0u;
    NativeSpanStep(&span, registers, cpu, cycles, 0xb05eu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
graphics_restore_y: {
    const bool wide = !registers->xf;
    const unsigned cycles = 4u + wide;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) || registers->sp < 0x1f00u || registers->sp > 0x1ffeu - wide)
        goto finished;
    Lufia2SpanFetch(registers, 0x83b05eu, 1u, span.instructions != 0u);
    uint16_t value = registers->read(registers->mem, ++registers->sp);
    if (wide)
        value |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
    Lufia2DecompApplyOperand(registers, 0xa0u, value, !wide);
    NativeSpanStep(&span, registers, cpu, cycles, 0xb05fu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
graphics_restore_x: {
    const bool wide = !registers->xf;
    const unsigned cycles = 4u + wide;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) || registers->sp < 0x1f00u || registers->sp > 0x1ffeu - wide)
        goto finished;
    Lufia2SpanFetch(registers, 0x83b05fu, 1u, span.instructions != 0u);
    uint16_t value = registers->read(registers->mem, ++registers->sp);
    if (wide)
        value |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
    Lufia2DecompApplyOperand(registers, 0xa2u, value, !wide);
    NativeSpanStep(&span, registers, cpu, cycles, 0xb060u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
graphics_restore_accumulator: {
    const bool wide = !registers->mf;
    const unsigned cycles = 4u + wide;
    if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) || registers->sp < 0x1f00u || registers->sp > 0x1ffeu - wide)
        goto finished;
    Lufia2SpanFetch(registers, 0x83b060u, 1u, span.instructions != 0u);
    uint16_t value = registers->read(registers->mem, ++registers->sp);
    if (wide)
        value |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
    Lufia2DecompApplyOperand(registers, 0xa9u, value, !wide);
    NativeSpanStep(&span, registers, cpu, cycles, 0xb061u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
}
graphics_return_graphics: {
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *lufia2_native_span_timing.deadline) || registers->sp < 0x1f00u || registers->sp > 0x1ffcu)
        goto finished;
    if (span.instructions)
        Lufia2SpanProbeOpcode(registers, 0x83b061u);
    const int cycles = Lufia2DecompRunReturn(registers, 0x83b061u, 0x6bu, true, registers->mf, true);
    if (!cycles)
        goto finished;
    NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    goto finished;
}
finished:
    return CompleteNativeSpan(&span, step_count);
}
static int Lufia2DecompRunFieldDivisionDelay(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count) {
    if ((pc != 0x80f81cu && pc != 0x80f81eu && pc != 0x80f820u) || registers->e ||
        !step_budget || (registers->xf && (registers->x > 0xffu || registers->y > 0xffu)) ||
        registers->waiting || registers->stopped || registers->nmiWanted || registers->irqWanted ||
        !Lufia2DecompFrameRangeQuiet(0x80f81cu, 0x80f821u))
        return 0;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 1u, &offset);
    const unsigned delta = pc - 0x80f81cu;
    if (!cart || offset < delta) return 0;
    const unsigned first = offset - delta;
    if (cart->romSize < first + 5u || Lufia2CodeDiffers(cart, first, "\xa5\x00\xc2\x20\x60", 5u))
        return 0;
    NativeSpanState span = {BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline), step_budget, 0, 0, 0, 0};
    if (pc == 0x80f820u) goto return_short;
    if (pc == 0x80f81eu) goto widen;
    {
        const uint16_t low = registers->dp;
        const uint16_t high = (uint16_t)(low + 1u);
        const bool wide = !registers->mf;
        const unsigned cycles = 3u + wide + ((low & 0xffu) != 0u);
        if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) || !Lufia2DecompIsWramByte(low) ||
            (wide && !Lufia2DecompIsWramByte(high)))
            goto finished;
        Lufia2SpanFetch(registers, 0x80f81cu, 2u, false);
        Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, low, high, wide), !wide);
        NativeSpanStep(&span, registers, cpu, cycles, 0xf81eu);
        NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    }
widen:
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *lufia2_native_span_timing.deadline)) goto finished;
    Lufia2SpanFetch(registers, 0x80f81eu, 2u, span.instructions != 0u);
    registers->mf = false;
    NativeSpanStep(&span, registers, cpu, 3u, 0xf820u);
return_short:
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *lufia2_native_span_timing.deadline) || registers->sp < 0x1f00u || registers->sp > 0x1ffdu)
        goto finished;
    Lufia2SpanFetch(registers, 0x80f820u, 1u, span.instructions != 0u);
    {
        uint16_t address = registers->read(registers->mem, ++registers->sp);
        address |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
        NativeSpanStep(&span, registers, cpu, 6u, (uint16_t)(address + 1u));
        NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    }
finished:
    if (!span.instructions) return 0;
    *step_count = span.progress ? span.instructions - span.progress : *step_count + span.instructions - 1;
    return (int)span.cycles;
}

int Lufia2DecompRunFieldRedrawFrame(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count) {
    if (pc >= 0x80f81cu)
        return Lufia2DecompRunFieldDivisionDelay(registers, cpu, pc, opcode,
            dynamic_epoch, write_epoch, step_budget, step_count);
    if (pc < 0x80f4ccu || pc > 0x80f4ecu || registers->e || registers->dp || !step_budget ||
        (pc < 0x80f4e7u && (registers->mf || registers->xf)) ||
        (registers->xf && (registers->x > 0xffu || registers->y > 0xffu)) ||
        registers->waiting || registers->stopped || registers->nmiWanted || registers->irqWanted ||
        !Lufia2DecompFrameRangeQuiet(0x80f4ccu, 0x80f4edu))
        return 0;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 1u, &offset);
    const unsigned delta = pc - 0x80f4ccu;
    if (!cart || offset < delta) return 0;
    const unsigned first = offset - delta;
    if (cart->romSize < first + 33u || Lufia2CodeDiffers(cart, first,
        "\xa5\x13\xa8\x18\x69\x10\x00\x85\x13\xa6\x15\xa5\x11\x20\x34\xf7"
        "\xa6\x30\xa4\x2d\x20\xc6\xf6\xc6\x17\xd0\xe5\x28\xab\x7a\xfa\x68\x6b", 33u))
        return 0;
    NativeSpanState span = {BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline), step_budget, 0, 0, 0, 0};
    switch (pc) {
    case 0x80f4ccu: goto load_row;
    case 0x80f4ceu: goto save_row;
    case 0x80f4cfu: goto clear_carry;
    case 0x80f4d0u: goto advance_row;
    case 0x80f4d3u: goto store_row;
    case 0x80f4d5u: goto load_layer;
    case 0x80f4d7u: goto load_column;
    case 0x80f4d9u: goto locate_cell;
    case 0x80f4dcu: goto load_cell;
    case 0x80f4deu: goto load_buffer;
    case 0x80f4e0u: goto copy_row;
    case 0x80f4e3u: goto count_rows;
    case 0x80f4e5u: goto repeat_row;
    case 0x80f4e7u: goto restore_status;
    case 0x80f4e8u: goto restore_bank;
    case 0x80f4e9u: goto restore_y;
    case 0x80f4eau: goto restore_x;
    case 0x80f4ebu: goto restore_a;
    case 0x80f4ecu: goto return_long;
    default: return 0;
    }
load_row:
    if (!NativeSpanStepAllowed(&span, cpu, 4u, *lufia2_native_span_timing.deadline)) goto finished;
    Lufia2SpanFetch(registers, 0x80f4ccu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, 0x13u, 0x14u, true), false);
    NativeSpanStep(&span, registers, cpu, 4u, 0xf4ceu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
save_row:
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline)) goto finished;
    Lufia2SpanFetch(registers, 0x80f4ceu, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa0u, registers->a, false);
    NativeSpanStep(&span, registers, cpu, 2u, 0xf4cfu);
clear_carry:
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline)) goto finished;
    Lufia2SpanFetch(registers, 0x80f4cfu, 1u, span.instructions != 0u);
    registers->c = false;
    NativeSpanStep(&span, registers, cpu, 2u, 0xf4d0u);
advance_row:
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *lufia2_native_span_timing.deadline)) goto finished;
    Lufia2SpanFetch(registers, 0x80f4d0u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x69u, 0x10u, false);
    NativeSpanStep(&span, registers, cpu, 3u, 0xf4d3u);
store_row:
    if (!NativeSpanStepAllowed(&span, cpu, 4u, *lufia2_native_span_timing.deadline)) goto finished;
    Lufia2SpanFetch(registers, 0x80f4d3u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, 0x13u, 0x14u, registers->a, true);
    NativeSpanStep(&span, registers, cpu, 4u, 0xf4d5u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
load_layer:
    if (!NativeSpanStepAllowed(&span, cpu, 4u, *lufia2_native_span_timing.deadline)) goto finished;
    Lufia2SpanFetch(registers, 0x80f4d5u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, Lufia2DecompReadData(registers, 0x15u, 0x16u, true), false);
    NativeSpanStep(&span, registers, cpu, 4u, 0xf4d7u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
load_column:
    if (!NativeSpanStepAllowed(&span, cpu, 4u, *lufia2_native_span_timing.deadline)) goto finished;
    Lufia2SpanFetch(registers, 0x80f4d7u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, Lufia2DecompReadData(registers, 0x11u, 0x12u, true), false);
    NativeSpanStep(&span, registers, cpu, 4u, 0xf4d9u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
locate_cell:
    pc = 0x80f4d9u;
    goto call_child;
load_cell:
    if (!NativeSpanStepAllowed(&span, cpu, 4u, *lufia2_native_span_timing.deadline)) goto finished;
    Lufia2SpanFetch(registers, 0x80f4dcu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa2u, Lufia2DecompReadData(registers, 0x30u, 0x31u, true), false);
    NativeSpanStep(&span, registers, cpu, 4u, 0xf4deu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
load_buffer:
    if (!NativeSpanStepAllowed(&span, cpu, 4u, *lufia2_native_span_timing.deadline)) goto finished;
    Lufia2SpanFetch(registers, 0x80f4deu, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa0u, Lufia2DecompReadData(registers, 0x2du, 0x2eu, true), false);
    NativeSpanStep(&span, registers, cpu, 4u, 0xf4e0u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
copy_row:
    pc = 0x80f4e0u;
call_child:
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *lufia2_native_span_timing.deadline) || registers->sp < 0x1f02u || registers->sp > 0x1fffu)
        goto finished;
    {
        if (span.instructions) Lufia2SpanProbeOpcode(registers, pc);
        const int cycles = Lufia2DecompRunDirectCallWithWidths(registers, pc, 0x20u,
            pc == 0x80f4d9u ? 0x80f734u : 0x80f6c6u, false, false, false);
        if (!cycles) goto finished;
        NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
        NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    }
    goto finished;
count_rows:
    if (!NativeSpanStepAllowed(&span, cpu, 7u, *lufia2_native_span_timing.deadline)) goto finished;
    Lufia2SpanFetch(registers, 0x80f4e3u, 2u, span.instructions != 0u);
    Lufia2DecompModifyWram(registers, 0xc6u, 0x17u, 0x18u, true);
    NativeSpanStep(&span, registers, cpu, 7u, 0xf4e5u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
repeat_row:
    {
        const unsigned cycles = registers->z ? 2u : 3u;
        if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline)) goto finished;
        Lufia2SpanFetch(registers, 0x80f4e5u, 2u, span.instructions != 0u);
        NativeSpanStep(&span, registers, cpu, cycles, registers->z ? 0xf4e7u : 0xf4ccu);
        if (!registers->z) goto load_row;
    }
restore_status:
    if (!NativeSpanStepAllowed(&span, cpu, 4u, *lufia2_native_span_timing.deadline) || registers->sp < 0x1f00u || registers->sp > 0x1ffeu)
        goto finished;
    Lufia2SpanFetch(registers, 0x80f4e7u, 1u, span.instructions != 0u);
    interp816_setFlags(registers, registers->read(registers->mem, ++registers->sp));
    NativeSpanStep(&span, registers, cpu, 4u, 0xf4e8u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
restore_bank:
    if (!NativeSpanStepAllowed(&span, cpu, 4u, *lufia2_native_span_timing.deadline) || registers->sp < 0x1f00u || registers->sp > 0x1ffeu)
        goto finished;
    Lufia2SpanFetch(registers, 0x80f4e8u, 1u, span.instructions != 0u);
    registers->db = registers->read(registers->mem, ++registers->sp);
    registers->z = registers->db == 0u;
    registers->n = (registers->db & 0x80u) != 0u;
    NativeSpanStep(&span, registers, cpu, 4u, 0xf4e9u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
restore_y:
    pc = 0x80f4e9u;
    goto pull_index;
restore_x:
    pc = 0x80f4eau;
pull_index:
    {
        const unsigned cycles = 4u + !registers->xf;
        if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) || registers->sp < 0x1f00u ||
            registers->sp > 0x1ffeu - !registers->xf)
            goto finished;
        Lufia2SpanFetch(registers, pc, 1u, span.instructions != 0u);
        uint16_t value = registers->read(registers->mem, ++registers->sp);
        if (!registers->xf) value |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
        Lufia2DecompApplyOperand(registers, pc == 0x80f4e9u ? 0xa0u : 0xa2u, value, registers->xf);
        NativeSpanStep(&span, registers, cpu, cycles, (uint16_t)(pc + 1u));
        NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
        if (pc == 0x80f4e9u) goto restore_x;
    }
restore_a:
    {
        const unsigned cycles = 4u + !registers->mf;
        if (!NativeSpanStepAllowed(&span, cpu, cycles, *lufia2_native_span_timing.deadline) || registers->sp < 0x1f00u ||
            registers->sp > 0x1ffeu - !registers->mf)
            goto finished;
        Lufia2SpanFetch(registers, 0x80f4ebu, 1u, span.instructions != 0u);
        uint16_t value = registers->read(registers->mem, ++registers->sp);
        if (!registers->mf) value |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
        Lufia2DecompApplyOperand(registers, 0xa9u, value, registers->mf);
        NativeSpanStep(&span, registers, cpu, cycles, 0xf4ecu);
        NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    }
return_long:
    if (!NativeSpanStepAllowed(&span, cpu, 6u, *lufia2_native_span_timing.deadline) || registers->sp < 0x1f00u || registers->sp > 0x1ffcu)
        goto finished;
    Lufia2SpanFetch(registers, 0x80f4ecu, 1u, span.instructions != 0u);
    {
        uint16_t address = registers->read(registers->mem, ++registers->sp);
        address |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
        registers->k = registers->read(registers->mem, ++registers->sp);
        NativeSpanStep(&span, registers, cpu, 6u, (uint16_t)(address + 1u));
        NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    }
finished:
    if (!span.instructions) return 0;
    *step_count = span.progress ? span.instructions - span.progress : *step_count + span.instructions - 1;
    return (int)span.cycles;
}
int Lufia2DecompRunFieldRowBufferSetup(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
    unsigned step_budget, long *step_count) {
    if (pc < 0x80f6c6u || pc > 0x80f6deu || !cpu || !cpu->ram ||
        registers->e || registers->mf || registers->xf || !step_budget ||
        registers->waiting || registers->stopped || registers->nmiWanted || registers->irqWanted ||
        !Lufia2DecompFrameRangeQuiet(0x80f6c6u, 0x80f6dfu))
        return 0;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 1u, &offset);
    const unsigned delta = pc - 0x80f6c6u;
    if (!cart || offset < delta) return 0;
    const unsigned first = offset - delta;
    if (cart->romSize < first + 25u || Lufia2CodeDiffers(cart, first,
        "\xa9\x10\x00\x85\x26\x98\x29\xc0\xff\x18\x65\x2a\x85\x5d\x18"
        "\x69\x40\x00\x85\x60\x98\x29\x3f\x00\xa8", 25u))
        return 0;
    const uint16_t count_low = (uint16_t)(registers->dp + 0x26u);
    const uint16_t count_high = (uint16_t)(registers->dp + 0x27u);
    const uint16_t buffer_low = (uint16_t)(registers->dp + 0x2au);
    const uint16_t buffer_high = (uint16_t)(registers->dp + 0x2bu);
    const uint16_t row_low = (uint16_t)(registers->dp + 0x5du);
    const uint16_t row_high = (uint16_t)(registers->dp + 0x5eu);
    const uint16_t next_row_low = (uint16_t)(registers->dp + 0x60u);
    const uint16_t next_row_high = (uint16_t)(registers->dp + 0x61u);
    const unsigned direct_penalty = (registers->dp & 0xffu) != 0u;
    NativeSpanState span = {BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline), step_budget, 0, 0, 0, 0};
    switch (pc) {
    case 0x80f6c6u: goto load_count;
    case 0x80f6c9u: goto store_count;
    case 0x80f6cbu: goto load_row;
    case 0x80f6ccu: goto mask_row;
    case 0x80f6cfu: goto clear_buffer_carry;
    case 0x80f6d0u: goto add_buffer;
    case 0x80f6d2u: goto store_row;
    case 0x80f6d4u: goto clear_row_carry;
    case 0x80f6d5u: goto add_row_stride;
    case 0x80f6d8u: goto store_next_row;
    case 0x80f6dau: goto load_column;
    case 0x80f6dbu: goto mask_column;
    case 0x80f6deu: goto store_column;
    default: return 0;
    }
load_count:
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *lufia2_native_span_timing.deadline)) goto finished;
    Lufia2SpanFetch(registers, 0x80f6c6u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, 16u, false);
    NativeSpanStep(&span, registers, cpu, 3u, 0xf6c9u);
store_count:
    if (!NativeSpanStepAllowed(&span, cpu, 4u + direct_penalty, *lufia2_native_span_timing.deadline) ||
        !Lufia2DecompIsWramByte(count_low) || !Lufia2DecompIsWramByte(count_high)) goto finished;
    Lufia2SpanFetch(registers, 0x80f6c9u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, count_low, count_high, registers->a, true);
    NativeSpanStep(&span, registers, cpu, 4u + direct_penalty, 0xf6cbu);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
load_row:
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline)) goto finished;
    Lufia2SpanFetch(registers, 0x80f6cbu, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, registers->y, false);
    NativeSpanStep(&span, registers, cpu, 2u, 0xf6ccu);
mask_row:
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *lufia2_native_span_timing.deadline)) goto finished;
    Lufia2SpanFetch(registers, 0x80f6ccu, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x29u, 0xffc0u, false);
    NativeSpanStep(&span, registers, cpu, 3u, 0xf6cfu);
clear_buffer_carry:
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline)) goto finished;
    Lufia2SpanFetch(registers, 0x80f6cfu, 1u, span.instructions != 0u);
    registers->c = false;
    NativeSpanStep(&span, registers, cpu, 2u, 0xf6d0u);
add_buffer:
    if (!NativeSpanStepAllowed(&span, cpu, 4u + direct_penalty, *lufia2_native_span_timing.deadline) ||
        !Lufia2DecompIsWramByte(buffer_low) || !Lufia2DecompIsWramByte(buffer_high)) goto finished;
    Lufia2SpanFetch(registers, 0x80f6d0u, 2u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x69u,
        Lufia2DecompReadData(registers, buffer_low, buffer_high, true), false);
    NativeSpanStep(&span, registers, cpu, 4u + direct_penalty, 0xf6d2u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
store_row:
    if (!NativeSpanStepAllowed(&span, cpu, 4u + direct_penalty, *lufia2_native_span_timing.deadline) ||
        !Lufia2DecompIsWramByte(row_low) || !Lufia2DecompIsWramByte(row_high)) goto finished;
    Lufia2SpanFetch(registers, 0x80f6d2u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, row_low, row_high, registers->a, true);
    NativeSpanStep(&span, registers, cpu, 4u + direct_penalty, 0xf6d4u);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
clear_row_carry:
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline)) goto finished;
    Lufia2SpanFetch(registers, 0x80f6d4u, 1u, span.instructions != 0u);
    registers->c = false;
    NativeSpanStep(&span, registers, cpu, 2u, 0xf6d5u);
add_row_stride:
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *lufia2_native_span_timing.deadline)) goto finished;
    Lufia2SpanFetch(registers, 0x80f6d5u, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x69u, 64u, false);
    NativeSpanStep(&span, registers, cpu, 3u, 0xf6d8u);
store_next_row:
    if (!NativeSpanStepAllowed(&span, cpu, 4u + direct_penalty, *lufia2_native_span_timing.deadline) ||
        !Lufia2DecompIsWramByte(next_row_low) || !Lufia2DecompIsWramByte(next_row_high)) goto finished;
    Lufia2SpanFetch(registers, 0x80f6d8u, 2u, span.instructions != 0u);
    Lufia2DecompWriteData(registers, next_row_low, next_row_high, registers->a, true);
    NativeSpanStep(&span, registers, cpu, 4u + direct_penalty, 0xf6dau);
    NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
load_column:
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline)) goto finished;
    Lufia2SpanFetch(registers, 0x80f6dau, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa9u, registers->y, false);
    NativeSpanStep(&span, registers, cpu, 2u, 0xf6dbu);
mask_column:
    if (!NativeSpanStepAllowed(&span, cpu, 3u, *lufia2_native_span_timing.deadline)) goto finished;
    Lufia2SpanFetch(registers, 0x80f6dbu, 3u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0x29u, 63u, false);
    NativeSpanStep(&span, registers, cpu, 3u, 0xf6deu);
store_column:
    if (!NativeSpanStepAllowed(&span, cpu, 2u, *lufia2_native_span_timing.deadline)) goto finished;
    Lufia2SpanFetch(registers, 0x80f6deu, 1u, span.instructions != 0u);
    Lufia2DecompApplyOperand(registers, 0xa0u, registers->a, false);
    NativeSpanStep(&span, registers, cpu, 2u, 0xf6dfu);
finished:
    if (!span.instructions) return 0;
    *step_count = span.progress ? span.instructions - span.progress : *step_count + span.instructions - 1;
    return (int)span.cycles;
}
int Lufia2DecompRunRamTransferSpan(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                          uint64_t dynamic_epoch, uint64_t write_epoch, unsigned step_budget,
                                          long *step_count) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) ||                                             \
    (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    return 0;
#endif
    const bool copying = pc == 0x83057du || pc == 0x86057du;
    const bool returning = pc == 0x830580u || pc == 0x860580u;
    if ((!copying && !returning) || !cpu || !cpu->ram || !g_snes || cpu->ram != g_snes->ram ||
        !g_snes->cart || registers->k != (pc >> 16) || registers->pc != (uint16_t)pc || registers->e ||
        !step_budget || registers->waiting || registers->stopped || registers->irqWanted ||
        registers->nmiWanted)
        return 0;
    const Cart *cart = g_snes->cart;
    if (cart->type != CART_LOROM || !cart->rom || cart->superfx || cart->cx4 || cart->dsp1 || cart->sdd1 ||
        cart->sa1)
        return 0;
    NativeSpanState span = {BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline), step_budget, 0, 0, 0, 0};
    if (returning) {
        if (opcode != 0x60u || !NativeSpanStepAllowed(&span, cpu, 6u, *lufia2_native_span_timing.deadline))
            return 0;
        const int cycles = Lufia2DecompRunReturn(registers, pc, opcode, false, registers->mf, true);
        if (!cycles)
            return 0;
        NativeSpanStep(&span, registers, cpu, (unsigned)cycles, registers->pc);
        NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
    } else {
        if (opcode != 0x54u || !Lufia2DecompFrameRangeQuiet(pc + 1u, pc + 3u))
            return 0;
        // A loop-head hook must run again before the next byte.
        const unsigned byte_limit = Lufia2DecompFrameRangeQuiet(pc, pc + 3u) ? 32u : 1u;
        const unsigned index_mask = registers->xf ? 0xffu : 0xffffu;
        while (span.instructions < byte_limit && NativeSpanStepAllowed(&span, cpu, 7u, *lufia2_native_span_timing.deadline)) {
            if (cpu->ram[0x057du] != 0x54u || registers->irqWanted || registers->nmiWanted)
                break;
            const uint32_t destination = ((uint32_t)cpu->ram[0x057eu] << 16) | registers->y;
            const uint32_t source = ((uint32_t)cpu->ram[0x057fu] << 16) | registers->x;
            if (!Lufia2DecompIsWramByte(destination) ||
                (!Lufia2DecompIsWramByte(source) && !Lufia2DecompIsLoRomDataByte(cart, source)))
                break;
            Lufia2SpanFetch(registers, pc, 1u, span.instructions != 0u);
            // Copies may rewrite this stub, so fetch both bank operands for every byte.
            const uint8_t destination_bank = registers->read(registers->mem, pc + 1u);
            const uint8_t source_bank = registers->read(registers->mem, pc + 2u);
            registers->db = destination_bank;
            const uint8_t value =
                registers->read(registers->mem, ((uint32_t)source_bank << 16) | registers->x);
            registers->write(registers->mem, ((uint32_t)destination_bank << 16) | registers->y, value);
            registers->x = (registers->x + 1u) & index_mask;
            registers->y = (registers->y + 1u) & index_mask;
            --registers->a;
            NativeSpanStep(&span, registers, cpu, 7u, registers->a == 0xffffu ? 0x0580u : 0x057du);
            NativeSpanSyncProgress(&span, cpu, &dynamic_epoch, &write_epoch);
            if (registers->a == 0xffffu)
                break;
        }
    }
    return CompleteNativeSpan(&span, step_count);
}

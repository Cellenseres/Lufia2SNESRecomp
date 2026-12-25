#include "render_timing_spans.h"

#include "native_span_support.h"
#include "rom_code_guard.h"

int Lufia2DecompRunBattleSpriteEdges(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                          uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    const bool begin = pc == 0x81b5c4u;
    if ((!begin && pc != 0x81b67fu) || opcode != (begin ? 0x64u : 0xabu) || registers->e ||
        (begin && (!registers->mf || registers->dp)) ||
        (!begin && (registers->sp < 0x1f00u || registers->sp > 0x1ffeu)) ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < (begin ? 3u : 4u))
        return 0;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, begin ? 2u : 1u, &offset);
    if (!cart || (begin && Lufia2CodeByteDiffers(cart, offset + 1u, 0x72u)))
        return 0;

    Lufia2SpanFetch(registers, pc, begin ? 2u : 1u, false);
    if (begin) {
        registers->write(registers->mem, 0x72u, 0u);
        registers->pc = 0xb5c6u;
    } else {
        registers->db = registers->read(registers->mem, ++registers->sp);
        registers->z = registers->db == 0u;
        registers->n = (registers->db & 0x80u) != 0u;
        registers->pc = 0xb680u;
    }
    registers->cyclesUsed = begin ? 3u : 4u;
    Lufia2SpanAccountInstruction(cpu, registers->cyclesUsed);
    *tail_steps = Lufia2SpanProgressChanged(dynamic_epoch, write_epoch) ? 0 : -1;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    return registers->cyclesUsed;
}

int Lufia2DecompRunBattleSpriteFrameBegin(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                      uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    if (pc != 0x81b5c9u || opcode != 0x8bu || registers->e ||
        !registers->mf || registers->xf || registers->dp ||
        registers->sp < 0x1f02u || registers->sp > 0x1fffu ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 18u)
        return 0;

    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 10u, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, "\xa9\x7e\x48\xab\x64\x58\xa0\x00\x00", 9u))
        return 0;

    Lufia2SpanFetch(registers, pc, 1u, false);
    registers->write(registers->mem, registers->sp--, registers->db);
    Lufia2SpanAccountInstruction(cpu, 3u);
    long progress = Lufia2SpanProgressChanged(dynamic_epoch, write_epoch) ? 1 : 0;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 1u, 2u, true);
    Lufia2DecompApplyOperand(registers, 0xa9u, 0x7eu, true);
    Lufia2SpanAccountInstruction(cpu, 2u);
    Lufia2SpanFetch(registers, pc + 3u, 1u, true);
    registers->write(registers->mem, registers->sp--, (uint8_t)registers->a);
    Lufia2SpanAccountInstruction(cpu, 3u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 3;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 4u, 1u, true);
    registers->db = registers->read(registers->mem, ++registers->sp);
    registers->z = registers->db == 0u;
    registers->n = (registers->db & 0x80u) != 0u;
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = 4;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 5u, 2u, true);
    registers->write(registers->mem, 0x58u, 0u);
    Lufia2SpanAccountInstruction(cpu, 3u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 5;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 7u, 3u, true);
    Lufia2DecompApplyOperand(registers, 0xa0u, 0u, false);
    registers->pc = 0xb5d3u;
    registers->cyclesUsed = 3u;
    Lufia2SpanAccountInstruction(cpu, 3u);
    *tail_steps = progress ? 6 - progress : -5;
    return 18;
}

int Lufia2DecompRunBattleSpriteGroup(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                  uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    struct SpriteGroup {
        uint16_t start;
        uint16_t enabled;
        uint16_t first_sprite;
        uint16_t source;
        uint16_t count;
        bool load_source;
    };
    static const struct SpriteGroup groups[] = {
        {0xb5d3u, 0x15d7u, 0x15c4u, 0x15d8u, 0x15dau, true},
        {0xb5e6u, 0x15dfu, 0x15c2u, 0x4c8au, 0x15e2u, false},
        {0xb5f9u, 0x15cfu, 0x15c5u, 0x493du, 0x15d2u, false},
        {0xb60cu, 0x15cbu, 0x15bau, 0x15ccu, 0x15ceu, true},
        {0xb61fu, 0x15c7u, 0x15b9u, 0x48c0u, 0x15cau, false},
        {0xb632u, 0x15e3u, 0x15c3u, 0x4dcau, 0x15e6u, false},
        {0xb659u, 0x15dbu, 0x15c1u, 0x4b4au, 0x15deu, false},
        {0xb66cu, 0x15e7u, 0x15c6u, 0x4b36u, 0x15eau, false},
    };
    if (opcode != 0xadu || registers->e || !registers->mf || registers->xf ||
        registers->db != 0x7eu || registers->dp || registers->waiting || registers->stopped ||
        registers->irqWanted || registers->nmiWanted)
        return 0;

    const struct SpriteGroup *group = NULL;
    for (unsigned index = 0; index < sizeof(groups) / sizeof(groups[0]); ++index) {
        if ((0x810000u | groups[index].start) == pc) {
            group = &groups[index];
            break;
        }
    }
    const unsigned source_cycles = group && group->load_source ? 5u : 3u;
    if (!group || BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 17u + source_cycles)
        return 0;

    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 19u, &offset);
    if (!cart)
        return 0;
    const uint8_t expected[] = {
        (uint8_t)group->enabled, (uint8_t)(group->enabled >> 8), 0xf0, 0x0e,
        0xa5, 0x58, 0x8d, (uint8_t)group->first_sprite, (uint8_t)(group->first_sprite >> 8),
        group->load_source ? 0xae : 0xa2, (uint8_t)group->source, (uint8_t)(group->source >> 8),
        0xad, (uint8_t)group->count, (uint8_t)(group->count >> 8), 0x20, 0x05, 0xb7,
    };
    if (Lufia2CodeDiffers(cart, offset + 1u, expected, sizeof(expected)))
        return 0;

    Lufia2SpanFetch(registers, pc, 3u, false);
    const uint8_t enabled = registers->read(registers->mem, 0x7e0000u | group->enabled);
    Lufia2DecompApplyOperand(registers, 0xa9u, enabled, true);
    Lufia2SpanAccountInstruction(cpu, 4u);
    long progress = Lufia2SpanReadProgressChanged(dynamic_epoch) ? 1 : 0;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 3u, 2u, true);
    if (!enabled) {
        registers->pc = (uint16_t)(pc + 19u);
        registers->cyclesUsed = 3u;
        Lufia2SpanAccountInstruction(cpu, 3u);
        *tail_steps = progress ? 1 : -1;
        return 7;
    }
    Lufia2SpanAccountInstruction(cpu, 2u);

    Lufia2SpanFetch(registers, pc + 5u, 2u, true);
    const uint8_t first_sprite = registers->read(registers->mem, 0x58u);
    Lufia2DecompApplyOperand(registers, 0xa9u, first_sprite, true);
    Lufia2SpanAccountInstruction(cpu, 3u);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = 3;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 7u, 3u, true);
    registers->write(registers->mem, 0x7e0000u | group->first_sprite, first_sprite);
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 4;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 10u, 3u, true);
    uint16_t source = group->source;
    if (group->load_source) {
        const uint32_t address = 0x7e0000u | source;
        source = Lufia2DecompReadData(registers, address, address + 1u, true);
    }
    Lufia2DecompApplyOperand(registers, 0xa2u, source, false);
    Lufia2SpanAccountInstruction(cpu, source_cycles);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = 5;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 13u, 3u, true);
    const uint8_t count = registers->read(registers->mem, 0x7e0000u | group->count);
    Lufia2DecompApplyOperand(registers, 0xa9u, count, true);
    registers->pc = (uint16_t)(pc + 16u);
    registers->cyclesUsed = 4u;
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = 6;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    *tail_steps = progress ? 6 - progress : -5;
    return 17u + source_cycles;
}

int Lufia2DecompRunBattleSpriteOverlayGroup(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                         uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    if (pc != 0x81b645u || opcode != 0xadu || registers->e || !registers->mf || registers->xf ||
        registers->db != 0x7eu || registers->dp || registers->waiting || registers->stopped ||
        registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 22u)
        return 0;

    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 17u, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, "\xd3\x15\xf0\x0f\xa5\x58\x85\x5f\xa2\x56\x49\xad\xd6\x15\xf0\x03", 16u))
        return 0;

    Lufia2SpanFetch(registers, pc, 3u, false);
    const uint8_t enabled = registers->read(registers->mem, 0x7e15d3u);
    Lufia2DecompApplyOperand(registers, 0xa9u, enabled, true);
    Lufia2SpanAccountInstruction(cpu, 4u);
    long progress = Lufia2SpanReadProgressChanged(dynamic_epoch) ? 1 : 0;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 3u, 2u, true);
    if (!enabled) {
        registers->pc = 0xb659u;
        registers->cyclesUsed = 3u;
        Lufia2SpanAccountInstruction(cpu, 3u);
        *tail_steps = progress ? 1 : -1;
        return 7;
    }
    Lufia2SpanAccountInstruction(cpu, 2u);

    Lufia2SpanFetch(registers, pc + 5u, 2u, true);
    const uint8_t first_sprite = registers->read(registers->mem, 0x58u);
    Lufia2DecompApplyOperand(registers, 0xa9u, first_sprite, true);
    Lufia2SpanAccountInstruction(cpu, 3u);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = 3;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 7u, 2u, true);
    registers->write(registers->mem, 0x5fu, first_sprite);
    Lufia2SpanAccountInstruction(cpu, 3u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 4;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 9u, 3u, true);
    Lufia2DecompApplyOperand(registers, 0xa2u, 0x4956u, false);
    Lufia2SpanAccountInstruction(cpu, 3u);
    Lufia2SpanFetch(registers, pc + 12u, 3u, true);
    const uint8_t count = registers->read(registers->mem, 0x7e15d6u);
    Lufia2DecompApplyOperand(registers, 0xa9u, count, true);
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = 6;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 15u, 2u, true);
    registers->pc = count ? 0xb656u : 0xb659u;
    registers->cyclesUsed = count ? 2u : 3u;
    Lufia2SpanAccountInstruction(cpu, registers->cyclesUsed);
    *tail_steps = progress ? 7 - progress : -6;
    return 19u + registers->cyclesUsed;
}

int Lufia2DecompRunBattleSpriteFrameExit(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                     uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    const bool record_ready = pc == 0x81b700u;
    if ((!record_ready && pc != 0x81b704u) || opcode != (record_ready ? 0xa9u : 0x6bu) ||
        registers->e || (record_ready && (!registers->mf || registers->dp)) ||
        (!record_ready && (registers->sp < 0x1f00u || registers->sp > 0x1ffcu)) ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < (record_ready ? 5u : 6u))
        return 0;

    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, record_ready ? 4u : 1u, &offset);
    if (!cart || (record_ready && Lufia2CodeDiffers(cart, offset + 1u, "\x40\x85\x72", 3u)))
        return 0;

    if (record_ready) {
        Lufia2SpanFetch(registers, pc, 2u, false);
        Lufia2DecompApplyOperand(registers, 0xa9u, 0x40u, true);
        Lufia2SpanAccountInstruction(cpu, 2u);

        Lufia2SpanFetch(registers, pc + 2u, 2u, true);
        registers->write(registers->mem, 0x72u, 0x40u);
        registers->pc = 0xb704u;
        registers->cyclesUsed = 3u;
        Lufia2SpanAccountInstruction(cpu, 3u);
        *tail_steps = Lufia2SpanProgressChanged(dynamic_epoch, write_epoch) ? 0 : -1;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
        return 5;
    }

    Lufia2SpanFetch(registers, pc, 1u, false);
    uint16_t target = registers->read(registers->mem, ++registers->sp);
    target |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
    registers->k = registers->read(registers->mem, ++registers->sp);
    registers->pc = (uint16_t)(target + 1u);
    registers->cyclesUsed = 6u;
    Lufia2SpanAccountInstruction(cpu, 6u);
    *tail_steps = Lufia2SpanReadProgressChanged(dynamic_epoch) ? 0 : -1;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    return 6;
}

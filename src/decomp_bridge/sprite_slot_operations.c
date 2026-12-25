#include "sprite_slot_operations.h"

#include "native_span_support.h"
#include "rom_code_guard.h"

typedef struct SpriteSlotSpan {
    uint32_t entry;
    uint8_t first, limit, length;
    bool byte_index;
    uint8_t rom[14];
} SpriteSlotSpan;

static const SpriteSlotSpan *FindSpriteSlotSpan(uint32_t pc, unsigned offset) {
    static const SpriteSlotSpan spans[] = {
        {0x868b77u, 0u, 48u, 13u, true,
            {0xbdu,0xd8u,0x11u,0xf0u,0x03u,0x20u,0x87u,0x8bu,0xe8u,0xe0u,0x30u,0xd0u,0xf3u}},
        {0x868bffu, 12u, 48u, 14u, false,
            {0xbdu,0xd8u,0x11u,0xf0u,0x03u,0x20u,0x1fu,0x8cu,0xe8u,0xe0u,0x30u,0x00u,0xd0u,0xf2u}},
        {0x868c10u, 0u, 12u, 14u, false,
            {0xbdu,0xd8u,0x11u,0xf0u,0x03u,0x20u,0x1fu,0x8cu,0xe8u,0xe0u,0x0cu,0x00u,0xd0u,0xf2u}},
    };
    for (unsigned index = 0u; index < sizeof spans / sizeof spans[0]; ++index)
        if (pc == spans[index].entry + offset)
            return &spans[index];
    return NULL;
}

static bool SpriteSlotSpanRomMatches(const Interp816 *registers, const SpriteSlotSpan *span,
    uint32_t pc, uint8_t opcode, unsigned first) {
    unsigned offset;
    const unsigned length = span->length - first;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, length, &offset);
    return cart && !Lufia2CodeDiffers(cart, offset + 1u, span->rom + first + 1u, length - 1u);
}

SpriteSlotScanResult Lufia2DecompRunSpriteSlotScan(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, unsigned remaining_steps, bool auto_quiescent,
    uint64_t dynamic_epoch) {
    SpriteSlotScanResult result = {0};
    const SpriteSlotSpan *span = FindSpriteSlotSpan(pc, 0u);
    if (!span || opcode != 0xbdu || registers->e || !registers->mf ||
        registers->xf != span->byte_index || registers->dp ||
        registers->waiting || registers->stopped || registers->nmiWanted || registers->irqWanted ||
        !Lufia2DecompIsWramByte(((uint32_t)registers->db << 16) | 0x11ffu) ||
        registers->x < span->first || registers->x >= span->limit)
        return result;

    const bool animation = span->byte_index;
    const unsigned limit = span->limit;
    const uint64_t time_budget = BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) / 16u;
    unsigned count = remaining_steps / 5u;
    if (count > 8u)
        count = 8u;
    if (count > time_budget)
        count = (unsigned)time_budget;
    if (count > limit - registers->x)
        count = limit - registers->x;
    if (!count)
        return result;

    const unsigned length = span->length;
    if (!SpriteSlotSpanRomMatches(registers, span, pc, opcode, 0u))
        return result;

    for (unsigned record = 0; record < count; ++record) {
        Lufia2SpanFetch(registers, pc, 3u, record != 0u);
        const unsigned address = 0x11d8u + registers->x;
        const uint8_t active = registers->read(registers->mem,
            ((uint32_t)registers->db << 16) | address);
        registers->a = (registers->a & 0xff00u) | active;
        registers->n = (active & 0x80u) != 0;
        registers->z = active == 0;
        const unsigned load_cycles = 4u + (address > 0x11ffu);
        Lufia2SpanAccountInstruction(cpu, load_cycles);
        if (auto_quiescent && Lufia2SpanReadProgressChanged(dynamic_epoch)) {
            dynamic_epoch = *lufia2_native_span_timing.read_epoch;
            Lufia2SpanFlushApu(cpu);
            result.progress = true;
            result.instructions = 0;
        }
        Lufia2SpanFetch(registers, pc + 3u, 2u, true);
        const unsigned branch_cycles = active ? 2u : 3u;
        Lufia2SpanAccountInstruction(cpu, branch_cycles);
        result.cycles += load_cycles + branch_cycles;
        result.instructions += 2u;
        registers->pc = (uint16_t)(pc + 5u);
        registers->cyclesUsed = branch_cycles;
        if (active) {
            if (registers->sp >= 0x1f02u && registers->sp <= 0x1fffu) {
                const uint64_t write_epoch = *lufia2_native_span_timing.write_epoch;
                Lufia2SpanFetch(registers, pc + 5u, 3u, true);
                const uint16_t return_address = (uint16_t)(pc + 7u);
                registers->write(registers->mem, registers->sp--, (uint8_t)(return_address >> 8));
                registers->write(registers->mem, registers->sp--, (uint8_t)return_address);
                registers->pc = animation ? 0x8b87u : 0x8c1fu;
                registers->cyclesUsed = 6u;
                Lufia2SpanAccountInstruction(cpu, 6u);
                result.cycles += 6u;
                ++result.instructions;
                if (auto_quiescent && Lufia2SpanProgressChanged(dynamic_epoch, write_epoch)) {
                    Lufia2SpanFlushApu(cpu);
                    result.progress = true;
                    result.instructions = 1u;
                }
            }
            break;
        }

        Lufia2SpanFetch(registers, pc + 8u, 1u, true);
        ++registers->x;
        registers->z = registers->x == 0;
        registers->n = false;
        Lufia2SpanAccountInstruction(cpu, 2u);
        const unsigned compare_cycles = animation ? 2u : 3u;
        Lufia2SpanFetch(registers, pc + 9u, compare_cycles, true);
        registers->c = registers->x >= limit;
        registers->z = registers->x == limit;
        registers->n = registers->x < limit;
        Lufia2SpanAccountInstruction(cpu, compare_cycles);
        Lufia2SpanFetch(registers, pc + length - 2u, 2u, true);
        registers->pc = (uint16_t)(registers->z ? pc + length : pc);
        registers->cyclesUsed = registers->z ? 2u : 3u;
        Lufia2SpanAccountInstruction(cpu, registers->cyclesUsed);
        result.cycles += 2u + compare_cycles + registers->cyclesUsed;
        result.instructions += 3u;
    }
    return result;
}

int Lufia2DecompRunSpriteSlotAdvance(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode) {
    const unsigned advance = 8u;
    const SpriteSlotSpan *span = FindSpriteSlotSpan(pc, advance);
    if (!span || opcode != 0xe8u || registers->e || registers->xf != span->byte_index ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < (span->byte_index ? 7u : 8u) ||
        !SpriteSlotSpanRomMatches(registers, span, pc, opcode, advance))
        return 0;

    const bool animation = span->byte_index;
    const unsigned length = span->length - advance;
    const unsigned limit = span->limit;
    Lufia2SpanFetch(registers, pc, 1u, false);
    const uint16_t next = (uint16_t)(registers->x + 1u);
    Lufia2DecompApplyOperand(registers, 0xa2u, animation ? (uint8_t)next : next, animation);
    Lufia2SpanAccountInstruction(cpu, 2u);

    const unsigned compare_cycles = animation ? 2u : 3u;
    Lufia2SpanFetch(registers, pc + 1u, compare_cycles, true);
    Lufia2DecompApplyOperand(registers, 0xe0u, limit, animation);
    Lufia2SpanAccountInstruction(cpu, compare_cycles);

    Lufia2SpanFetch(registers, pc + length - 2u, 2u, true);
    registers->pc = (uint16_t)(registers->z ? pc + length : pc - 8u);
    registers->cyclesUsed = registers->z ? 2u : 3u;
    Lufia2SpanAccountInstruction(cpu, registers->cyclesUsed);
    return 2u + compare_cycles + registers->cyclesUsed;
}

int Lufia2DecompRunActorMenuClear(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode) {
    if (pc != 0x81f1ceu || opcode != 0xcau || registers->e || !registers->mf ||
        registers->xf || registers->dp || registers->waiting || registers->stopped ||
        registers->nmiWanted || registers->irqWanted ||
        registers->x <= 0x0b77u || registers->x > 0x0badu ||
        !Lufia2DecompIsWramByte(((uint32_t)registers->db << 16) | 0x0badu))
        return 0;

    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 9u, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, "\x9e\x00\x00\xe0\x77\x0b\xd0\xf7", 8u))
        return 0;

    const uint64_t budget = BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) / 14u;
    unsigned count = budget < 8u ? (unsigned)budget : 8u;
    const unsigned remaining = registers->x - 0x0b77u;
    if (count > remaining)
        count = remaining;
    if (!count)
        return 0;

    unsigned cycles = 0;
    for (unsigned i = 0; i < count; ++i) {
        Lufia2SpanFetch(registers, pc, 1u, i != 0u);
        --registers->x;
        registers->n = false;
        registers->z = false;
        Lufia2SpanAccountInstruction(cpu, 2u);

        Lufia2SpanFetch(registers, pc + 1u, 3u, true);
        registers->write(registers->mem, ((uint32_t)registers->db << 16) | registers->x, 0u);
        Lufia2SpanAccountInstruction(cpu, 6u);
        Lufia2SpanFlushApu(cpu);

        Lufia2SpanFetch(registers, pc + 4u, 3u, true);
        Lufia2DecompApplyOperand(registers, 0xe0u, 0x0b77u, false);
        Lufia2SpanAccountInstruction(cpu, 3u);

        Lufia2SpanFetch(registers, pc + 7u, 2u, true);
        registers->cyclesUsed = registers->z ? 2u : 3u;
        registers->pc = registers->z ? 0xf1d7u : 0xf1ceu;
        Lufia2SpanAccountInstruction(cpu, registers->cyclesUsed);
        cycles += 11u + registers->cyclesUsed;
    }
    return (int)cycles;
}

#include "battle_effect_commands.h"

#include "native_span_support.h"
#include "rom_code_guard.h"

static void Lufia2MessageTickSyncProgress(CpuState *cpu, uint64_t *dynamic_epoch, uint64_t *write_epoch) {
    // Interrupt-owned loops flush only at the bridge threshold or exit.
    if (!g_snes->inNmi) {
        Lufia2SpanSyncProgress(cpu, dynamic_epoch, write_epoch);
        return;
    }
    *dynamic_epoch = *lufia2_native_span_timing.read_epoch;
    *write_epoch = *lufia2_native_span_timing.write_epoch;
}

uint8_t Lufia2BattleMessageTickOpcode(uint32_t pc) {
    switch (pc) {
    case 0x85ab28u: return 0xc2u;
    case 0x85ab2au: return 0xadu;
    case 0x85ab2fu: return 0xceu;
    case 0x85ab34u: return 0xa9u;
    case 0x85ab53u: return 0xe2u;
    case 0x85ab52u: case 0x85ab5au: return 0x60u;
    default: return 0u;
    }
}

int Lufia2DecompRunBattleMessageTick(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                          uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps,
                                          bool probe_first) {
    if (!Lufia2DecompFrameRangeQuiet(0x85ab28u, 0x85ab5bu))
        return 0;
    if (pc == 0x85ab52u || pc == 0x85ab5au)
        return RunBattleEffectDispatchReturn(registers, cpu, pc, opcode,
            dynamic_epoch, write_epoch, tail_steps, probe_first);
    const bool begin = pc == 0x85ab28u;
    const bool load = pc == 0x85ab2au;
    const bool decrement = pc == 0x85ab2fu;
    const bool expire = pc == 0x85ab34u;
    const bool keep = pc == 0x85ab53u;
    const uint32_t bank = (uint32_t)registers->db << 16;
    const unsigned budget = expire ? 42u : keep ? 9u : begin ? 21u : load ? 18u : 11u;
    if ((!begin && !load && !decrement && !expire && !keep) ||
        opcode != Lufia2BattleMessageTickOpcode(pc) ||
        registers->e || (!begin && !keep && registers->mf) || registers->dp ||
        !Lufia2DecompIsWramByte(bank + 0x1258u) || !Lufia2DecompIsWramByte(bank + 0x1b28u) ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < budget)
        return 0;

    unsigned offset;
    if (keep) {
        const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 7u, &offset);
        if (!cart || Lufia2CodeDiffers(cart, offset + 1u, "\x20\xa9\x01\x8d\x28\x1b", 6u))
            return 0;
        Lufia2SpanFetch(registers, pc, 2u, probe_first);
        registers->mf = true;
        Lufia2SpanAccountInstruction(cpu, 3u);
        Lufia2SpanFetch(registers, pc + 2u, 2u, true);
        Lufia2DecompApplyOperand(registers, 0xa9u, 1u, true);
        Lufia2SpanAccountInstruction(cpu, 2u);
        Lufia2SpanFetch(registers, pc + 4u, 3u, true);
        registers->write(registers->mem, bank + 0x1b28u, 1u);
        registers->pc = 0xab5au;
        registers->cyclesUsed = 4u;
        Lufia2SpanAccountInstruction(cpu, 4u);
        *tail_steps = Lufia2SpanProgressChanged(dynamic_epoch, write_epoch) ? 0 : -2;
        Lufia2MessageTickSyncProgress(cpu, &dynamic_epoch, &write_epoch);
        return 9;
    }
    if (expire) {
        const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 30u, &offset);
        if (!cart || Lufia2CodeDiffers(cart, offset + 1u,
            "\xff\xff\x8d\x58\x12\xa9\xff\xff\x8d\x5a\x12\xa9\xff\xff\x8d\x5c\x12"
            "\xe2\x20\xa9\x04\x14\xdb\x9c\x68\x12\x9c\x27\x1b", 29u))
            return 0;
        long progress = 0;
        for (unsigned position = 0; position < 3u; ++position) {
            const uint32_t entry = pc + position * 6u;
            const uint32_t destination = bank + 0x1258u + position * 2u;
            Lufia2SpanFetch(registers, entry, 3u, position != 0u || probe_first);
            Lufia2DecompApplyOperand(registers, 0xa9u, 0xffffu, false);
            Lufia2SpanAccountInstruction(cpu, 3u);
            Lufia2SpanFetch(registers, entry + 3u, 3u, true);
            Lufia2DecompWriteData(registers, destination, destination + 1u, 0xffffu, true);
            Lufia2SpanAccountInstruction(cpu, 5u);
            if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
                progress = 2 + position * 2u;
            Lufia2MessageTickSyncProgress(cpu, &dynamic_epoch, &write_epoch);
        }
        Lufia2SpanFetch(registers, pc + 18u, 2u, true);
        registers->mf = true;
        Lufia2SpanAccountInstruction(cpu, 3u);
        Lufia2SpanFetch(registers, pc + 20u, 2u, true);
        Lufia2DecompApplyOperand(registers, 0xa9u, 4u, true);
        Lufia2SpanAccountInstruction(cpu, 2u);
        Lufia2SpanFetch(registers, pc + 22u, 2u, true);
        Lufia2DecompModifyWram(registers, 0x14u, 0xdbu, 0xdcu, false);
        Lufia2SpanAccountInstruction(cpu, 5u);
        if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
            progress = 9;
        Lufia2MessageTickSyncProgress(cpu, &dynamic_epoch, &write_epoch);
        static const uint16_t clear_fields[] = {0x1268u, 0x1b27u};
        for (unsigned field = 0; field < 2u; ++field) {
            Lufia2SpanFetch(registers, pc + 24u + field * 3u, 3u, true);
            registers->write(registers->mem, bank + clear_fields[field], 0u);
            Lufia2SpanAccountInstruction(cpu, 4u);
            if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
                progress = 10 + field;
            Lufia2MessageTickSyncProgress(cpu, &dynamic_epoch, &write_epoch);
        }
        registers->pc = 0xab52u;
        registers->cyclesUsed = 4u;
        *tail_steps = progress ? 11 - progress : -10;
        return 42;
    }

    static const uint8_t signature[] = {0xc2,0x20,0xad,0x64,0x12,0xf0,0x24,0xce,0x64,0x12,0xd0,0x1f};
    const unsigned first = begin ? 0u : load ? 2u : 7u;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, sizeof(signature) - first, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset, signature + first, sizeof(signature) - first))
        return 0;
    unsigned cycles = 0;
    long instructions = 0, progress = 0;
    if (begin) {
        Lufia2SpanFetch(registers, pc, 2u, probe_first);
        registers->mf = false;
        Lufia2SpanAccountInstruction(cpu, 3u);
        cycles = 3;
        instructions = 1;
    }
    if (!decrement) {
        Lufia2SpanFetch(registers, 0x85ab2au, 3u, begin || probe_first);
        Lufia2DecompApplyOperand(registers, 0xa9u,
            Lufia2DecompReadData(registers, bank + 0x1264u, bank + 0x1265u, true), false);
        Lufia2SpanAccountInstruction(cpu, 5u);
        ++instructions;
        if (Lufia2SpanReadProgressChanged(dynamic_epoch))
            progress = instructions;
        Lufia2MessageTickSyncProgress(cpu, &dynamic_epoch, &write_epoch);
        Lufia2SpanFetch(registers, 0x85ab2du, 2u, true);
        ++instructions;
        const bool zero = registers->z;
        Lufia2SpanAccountInstruction(cpu, zero ? 3u : 2u);
        cycles += zero ? 8u : 7u;
        if (zero) {
            registers->pc = 0xab53u;
            registers->cyclesUsed = 3u;
            *tail_steps = progress ? instructions - progress : 1 - instructions;
            return cycles;
        }
    }
    Lufia2SpanFetch(registers, 0x85ab2fu, 3u, !decrement || probe_first);
    Lufia2DecompModifyWram(registers, 0xceu, bank + 0x1264u, bank + 0x1265u, true);
    Lufia2SpanAccountInstruction(cpu, 8u);
    ++instructions;
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = instructions;
    Lufia2MessageTickSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    Lufia2SpanFetch(registers, 0x85ab32u, 2u, true);
    ++instructions;
    registers->pc = registers->z ? 0xab34u : 0xab53u;
    registers->cyclesUsed = registers->z ? 2u : 3u;
    Lufia2SpanAccountInstruction(cpu, registers->cyclesUsed);
    *tail_steps = progress ? instructions - progress : 1 - instructions;
    return cycles + 8u + registers->cyclesUsed;
}

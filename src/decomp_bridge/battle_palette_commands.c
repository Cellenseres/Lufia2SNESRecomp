#include "battle_effect_commands.h"

#include "native_span_support.h"
#include "rom_code_guard.h"

int Lufia2DecompRunPaletteBrightnessFrame(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                                uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    const bool skip_to_finish = pc == 0x81b3c9u;
    const bool widen = pc == 0x81b3d3u;
    const bool narrow = pc == 0x81b3f1u;
    if (skip_to_finish || widen || narrow) {
        if (opcode != (skip_to_finish ? 0x80u : widen ? 0xc2u : 0xe2u) ||
            registers->e || registers->mf == narrow || registers->xf ||
            registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
            BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 3u)
            return 0;
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 2u, &offset);
        if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, (skip_to_finish ? 0x28u : 0x20u)))
            return 0;
        Lufia2SpanFetch(registers, pc, 2u, false);
        if (!skip_to_finish)
            registers->mf = narrow;
        registers->pc = skip_to_finish ? 0xb3f3u : (uint16_t)(pc + 2u);
        registers->cyclesUsed = 3u;
        Lufia2SpanAccountInstruction(cpu, 3u);
        *tail_steps = -1;
        return 3;
    }
    const bool finish = pc == 0x81b3f3u;
    if ((!finish && pc != 0x81b396u) || opcode != (finish ? 0xa9u : 0x7bu) ||
        registers->e || !registers->mf || registers->xf || registers->dp ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < (finish ? 5u : 29u))
        return 0;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, finish ? 4u : 17u, &offset);
    if (!cart || (finish ? Lufia2CodeDiffers(cart, offset + 1u, "\x80\x85\x73", 3u) :
        Lufia2CodeDiffers(cart, offset + 1u,
            "\xa5\x11\xc2\x20\xeb\x4a\x4a\x4a\xaa\xa9\x0f\x00\x85\x17\xe2\x20", 16u)))
        return 0;

    if (finish) {
        Lufia2SpanFetch(registers, pc, 2u, false);
        Lufia2DecompApplyOperand(registers, 0xa9u, 0x80u, true);
        Lufia2SpanAccountInstruction(cpu, 2u);
        Lufia2SpanFetch(registers, pc + 2u, 2u, true);
        registers->write(registers->mem, 0x73u, 0x80u);
        registers->pc = 0xb3f7u;
        registers->cyclesUsed = 3u;
        Lufia2SpanAccountInstruction(cpu, 3u);
        *tail_steps = Lufia2SpanProgressChanged(dynamic_epoch, write_epoch) ? 0 : -1;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
        return 5;
    }

    Lufia2SpanFetch(registers, pc, 1u, false);
    Lufia2DecompApplyOperand(registers, 0xa9u, registers->dp, false);
    Lufia2SpanAccountInstruction(cpu, 2u);
    Lufia2SpanFetch(registers, pc + 1u, 2u, true);
    Lufia2DecompApplyOperand(registers, 0xa9u, registers->read(registers->mem, 0x11u), true);
    Lufia2SpanAccountInstruction(cpu, 3u);
    long progress = Lufia2SpanReadProgressChanged(dynamic_epoch) ? 2 : 0;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    Lufia2SpanFetch(registers, pc + 3u, 2u, true);
    registers->mf = false;
    Lufia2SpanAccountInstruction(cpu, 3u);
    Lufia2SpanFetch(registers, pc + 5u, 1u, true);
    registers->a = (uint16_t)((registers->a >> 8) | (registers->a << 8));
    registers->z = (uint8_t)registers->a == 0u;
    registers->n = (registers->a & 0x80u) != 0u;
    Lufia2SpanAccountInstruction(cpu, 3u);
    for (unsigned shift = 0; shift < 3u; ++shift) {
        Lufia2SpanFetch(registers, pc + 6u + shift, 1u, true);
        registers->c = (registers->a & 1u) != 0u;
        Lufia2DecompApplyOperand(registers, 0xa9u, registers->a >> 1, false);
        Lufia2SpanAccountInstruction(cpu, 2u);
    }
    Lufia2SpanFetch(registers, pc + 9u, 1u, true);
    Lufia2DecompApplyOperand(registers, 0xa2u, registers->a, false);
    Lufia2SpanAccountInstruction(cpu, 2u);
    Lufia2SpanFetch(registers, pc + 10u, 3u, true);
    Lufia2DecompApplyOperand(registers, 0xa9u, 15u, false);
    Lufia2SpanAccountInstruction(cpu, 3u);
    Lufia2SpanFetch(registers, pc + 13u, 2u, true);
    Lufia2DecompWriteData(registers, 0x17u, 0x18u, 15u, true);
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 10;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    Lufia2SpanFetch(registers, pc + 15u, 2u, true);
    registers->mf = true;
    registers->pc = 0xb3a7u;
    registers->cyclesUsed = 3u;
    Lufia2SpanAccountInstruction(cpu, 3u);
    *tail_steps = progress ? 11 - progress : -10;
    return 29;
}

int Lufia2DecompRunPaletteBrightnessLevel(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                                uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    const bool brighten = pc == 0x81b3cbu;
    const bool resume = pc == 0x81b3abu;
    const unsigned cycles = brighten ? 11u : resume ? 8u : 13u;
    if ((!brighten && !resume && pc != 0x81b3a7u) ||
        opcode != (brighten ? 0xa9u : resume ? 0x18u : 0xa5u) ||
        registers->e || !registers->mf || registers->xf || registers->dp ||
        (registers->db & 0x7fu) >= 0x40u ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < cycles)
        return 0;
    unsigned offset;
    const unsigned length = brighten ? 8u : resume ? 6u : 10u;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, length, &offset);
    const uint8_t *signature = (const uint8_t *)(brighten ? "\xa9\x40\x38\xe5\x13\x8d\x02\x42" :
        resume ? "\x18\x69\x40\x8d\x02\x42" : "\xa5\x13\x10\x20\x18\x69\x40\x8d\x02\x42");
    if (!cart || Lufia2CodeDiffers(cart, offset, signature, length))
        return 0;

    long progress = 0;
    if (!brighten && !resume) {
        Lufia2SpanFetch(registers, pc, 2u, false);
        Lufia2DecompApplyOperand(registers, 0xa9u, registers->read(registers->mem, 0x13u), true);
        Lufia2SpanAccountInstruction(cpu, 3u);
        progress = Lufia2SpanReadProgressChanged(dynamic_epoch) ? 1 : 0;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
        Lufia2SpanFetch(registers, pc + 2u, 2u, true);
        if (!registers->n) {
            registers->pc = 0xb3cbu;
            registers->cyclesUsed = 3u;
            Lufia2SpanAccountInstruction(cpu, 3u);
            *tail_steps = progress ? 1 : -1;
            return 6;
        }
        Lufia2SpanAccountInstruction(cpu, 2u);
    }

    const uint32_t body_pc = brighten || resume ? pc : pc + 4u;
    if (brighten) {
        Lufia2SpanFetch(registers, body_pc, 2u, false);
        Lufia2DecompApplyOperand(registers, 0xa9u, 0x40u, true);
        Lufia2SpanAccountInstruction(cpu, 2u);
        Lufia2SpanFetch(registers, body_pc + 2u, 1u, true);
        registers->c = true;
        Lufia2SpanAccountInstruction(cpu, 2u);
        Lufia2SpanFetch(registers, body_pc + 3u, 2u, true);
        Lufia2DecompApplyOperand(registers, 0xe9u, registers->read(registers->mem, 0x13u), true);
        Lufia2SpanAccountInstruction(cpu, 3u);
        if (Lufia2SpanReadProgressChanged(dynamic_epoch))
            progress = 3;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    } else {
        Lufia2SpanFetch(registers, body_pc, 1u, !resume);
        registers->c = false;
        Lufia2SpanAccountInstruction(cpu, 2u);
        Lufia2SpanFetch(registers, body_pc + 1u, 2u, true);
        Lufia2DecompApplyOperand(registers, 0x69u, 0x40u, true);
        Lufia2SpanAccountInstruction(cpu, 2u);
    }
    Lufia2SpanFetch(registers, body_pc + (brighten ? 5u : 3u), 3u, true);
    registers->write(registers->mem, ((uint32_t)registers->db << 16) | 0x4202u, (uint8_t)registers->a);
    registers->pc = brighten ? 0xb3d3u : 0xb3b1u;
    registers->cyclesUsed = 4u;
    Lufia2SpanAccountInstruction(cpu, 4u);
    const long instructions = brighten ? 4 : resume ? 3 : 5;
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = instructions;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    *tail_steps = progress ? instructions - progress : 1 - instructions;
    return cycles;
}

int Lufia2DecompRunBattlePaletteResourceCopy(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                          uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    if (pc != 0x81914au || opcode != 0xb7u || registers->e || !registers->mf ||
        registers->xf || registers->dp || !cpu->ram || cpu->ram != g_snes->ram ||
        (registers->db & 0x7fu) >= 0x40u ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 24u)
        return 0;
    // The port write must not overwrite the direct-page pointers.
    if (g_snes->ramAdr < 0x10000u)
        return 0;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 11u, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, "\x08\x8d\x80\x21\x91\x0b\xc8\xca\xd0\xf5", 10u))
        return 0;
    const uint32_t source = ((cpu->ram[8u] | ((uint32_t)cpu->ram[9u] << 8) |
        ((uint32_t)cpu->ram[10u] << 16)) + registers->y) & 0xffffffu;
    const uint32_t destination_offset = (cpu->ram[11u] | ((uint32_t)cpu->ram[12u] << 8)) + registers->y;
    const uint32_t destination = ((uint32_t)registers->db << 16) | destination_offset;
    if (!Lufia2DecompIsLoRomDataByte(cart, source) || destination_offset > 0xffffu ||
        !Lufia2DecompIsWramByte(destination))
        return 0;

    Lufia2SpanFetch(registers, pc, 2u, false);
    uint32_t pointer = Lufia2DecompReadData(registers, 8u, 9u, true);
    pointer |= (uint32_t)registers->read(registers->mem, 10u) << 16;
    Lufia2DecompApplyOperand(registers, 0xa9u,
        registers->read(registers->mem, (pointer + registers->y) & 0xffffffu), true);
    Lufia2SpanAccountInstruction(cpu, 6u);
    long progress = Lufia2SpanReadProgressChanged(dynamic_epoch) ? 1 : 0;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 2u, 3u, true);
    registers->write(registers->mem, ((uint32_t)registers->db << 16) | 0x2180u, (uint8_t)registers->a);
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 2;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 5u, 2u, true);
    const uint16_t target = Lufia2DecompReadData(registers, 11u, 12u, true);
    registers->write(registers->mem, ((uint32_t)registers->db << 16) + target + registers->y,
        (uint8_t)registers->a);
    Lufia2SpanAccountInstruction(cpu, 7u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 3;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, pc + 7u, 1u, true);
    Lufia2DecompApplyOperand(registers, 0xa0u, (uint16_t)(registers->y + 1u), false);
    Lufia2SpanAccountInstruction(cpu, 2u);
    Lufia2SpanFetch(registers, pc + 8u, 1u, true);
    Lufia2DecompApplyOperand(registers, 0xa2u, (uint16_t)(registers->x - 1u), false);
    Lufia2SpanAccountInstruction(cpu, 2u);
    Lufia2SpanFetch(registers, pc + 9u, 2u, true);
    registers->pc = registers->z ? 0x9155u : 0x914au;
    registers->cyclesUsed = registers->z ? 2u : 3u;
    Lufia2SpanAccountInstruction(cpu, registers->cyclesUsed);
    *tail_steps = progress ? 6 - progress : -5;
    return 21u + registers->cyclesUsed;
}

int Lufia2DecompRunBrightnessCommandRead(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                              uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    if ((pc != 0x819853u && pc != 0x819935u) || opcode != 0x7bu || registers->e ||
        !registers->mf || registers->xf || registers->dp || !cpu->ram || cpu->ram != g_snes->ram ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 43u)
        return 0;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 18u, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u,
        "\xa7\xc3\x85\x11\xc2\x20\xaa\xe6\xc3\xa7\xc3\xe6\xc3\xe2\x20\x85\x13", 17u))
        return 0;
    const uint32_t pointer = cpu->ram[0xc3u] | ((uint32_t)cpu->ram[0xc4u] << 8) |
        ((uint32_t)cpu->ram[0xc5u] << 16);
    const uint32_t next = (pointer & 0xff0000u) | (uint16_t)(pointer + 1u);
    if (!Lufia2DecompIsLoRomDataByte(cart, pointer) || !Lufia2DecompIsLoRomDataByte(cart, next) ||
        !Lufia2DecompIsLoRomDataByte(cart, (next + 1u) & 0xffffffu))
        return 0;

    Lufia2SpanFetch(registers, pc, 1u, false);
    Lufia2DecompApplyOperand(registers, 0xa9u, registers->dp, false);
    Lufia2SpanAccountInstruction(cpu, 2u);
    Lufia2SpanFetch(registers, pc + 1u, 2u, true);
    uint32_t source = Lufia2DecompReadData(registers, 0xc3u, 0xc4u, true);
    source |= (uint32_t)registers->read(registers->mem, 0xc5u) << 16;
    Lufia2DecompApplyOperand(registers, 0xa9u, registers->read(registers->mem, source), true);
    Lufia2SpanAccountInstruction(cpu, 6u);
    long progress = Lufia2SpanReadProgressChanged(dynamic_epoch) ? 2 : 0;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    Lufia2SpanFetch(registers, pc + 3u, 2u, true);
    registers->write(registers->mem, 0x11u, (uint8_t)registers->a);
    Lufia2SpanAccountInstruction(cpu, 3u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 3;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    Lufia2SpanFetch(registers, pc + 5u, 2u, true);
    registers->mf = false;
    Lufia2SpanAccountInstruction(cpu, 3u);
    Lufia2SpanFetch(registers, pc + 7u, 1u, true);
    Lufia2DecompApplyOperand(registers, 0xa2u, registers->a, false);
    Lufia2SpanAccountInstruction(cpu, 2u);

    for (unsigned increment = 0; increment < 2u; ++increment) {
        Lufia2SpanFetch(registers, pc + 8u + increment * 4u, 2u, true);
        Lufia2DecompModifyWram(registers, 0xe6u, 0xc3u, 0xc4u, true);
        Lufia2SpanAccountInstruction(cpu, 7u);
        if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
            progress = increment ? 8 : 6;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
        if (!increment) {
            Lufia2SpanFetch(registers, pc + 10u, 2u, true);
            source = Lufia2DecompReadData(registers, 0xc3u, 0xc4u, true);
            source |= (uint32_t)registers->read(registers->mem, 0xc5u) << 16;
            Lufia2DecompApplyOperand(registers, 0xa9u,
                Lufia2DecompReadData(registers, source, (source + 1u) & 0xffffffu, true), false);
            Lufia2SpanAccountInstruction(cpu, 7u);
            if (Lufia2SpanReadProgressChanged(dynamic_epoch))
                progress = 7;
            Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
        }
    }
    Lufia2SpanFetch(registers, pc + 14u, 2u, true);
    registers->mf = true;
    Lufia2SpanAccountInstruction(cpu, 3u);
    Lufia2SpanFetch(registers, pc + 16u, 2u, true);
    registers->write(registers->mem, 0x13u, (uint8_t)registers->a);
    registers->pc = (uint16_t)(pc + 18u);
    registers->cyclesUsed = 3u;
    Lufia2SpanAccountInstruction(cpu, 3u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 10;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    *tail_steps = progress ? 10 - progress : -9;
    return 43;
}

int Lufia2DecompRunBrightnessCommandClamp(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                               uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    const uint32_t level_address = ((uint32_t)registers->db << 16) + 0x1bf1u + registers->x;
    if (pc != 0x819947u || opcode != 0x18u || registers->e || !registers->mf || registers->xf ||
        registers->dp || registers->x > 0xffu || !Lufia2DecompIsWramByte(level_address) ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 28u)
        return 0;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 24u, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u,
        "\x7d\xf1\x1b\xc9\x40\x90\x0e\xc9\xc0\xb0\x0a\xa5\x13\x10\x04\xa9\xc0\x80\x02\xa9\x40\x85\x13", 23u))
        return 0;

    Lufia2SpanFetch(registers, pc, 1u, false);
    registers->c = false;
    Lufia2SpanAccountInstruction(cpu, 2u);
    Lufia2SpanFetch(registers, pc + 1u, 3u, true);
    Lufia2DecompApplyOperand(registers, 0x69u, registers->read(registers->mem, level_address), true);
    unsigned cycles = 6u + (registers->x >= 15u);
    Lufia2SpanAccountInstruction(cpu, cycles - 2u);
    long progress = Lufia2SpanReadProgressChanged(dynamic_epoch) ? 2 : 0;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    Lufia2SpanFetch(registers, pc + 4u, 2u, true);
    Lufia2DecompApplyOperand(registers, 0xc9u, 0x40u, true);
    Lufia2SpanAccountInstruction(cpu, 2u);
    Lufia2SpanFetch(registers, pc + 6u, 2u, true);
    const bool below_white = !registers->c;
    Lufia2SpanAccountInstruction(cpu, below_white ? 3u : 2u);
    cycles += below_white ? 5u : 4u;
    long instructions = 4;
    if (!below_white) {
        Lufia2SpanFetch(registers, pc + 8u, 2u, true);
        Lufia2DecompApplyOperand(registers, 0xc9u, 0xc0u, true);
        Lufia2SpanAccountInstruction(cpu, 2u);
        Lufia2SpanFetch(registers, pc + 10u, 2u, true);
        const bool at_black = registers->c;
        Lufia2SpanAccountInstruction(cpu, at_black ? 3u : 2u);
        cycles += at_black ? 5u : 4u;
        instructions += 2;
        if (!at_black) {
            Lufia2SpanFetch(registers, pc + 12u, 2u, true);
            Lufia2DecompApplyOperand(registers, 0xa9u, registers->read(registers->mem, 0x13u), true);
            Lufia2SpanAccountInstruction(cpu, 3u);
            if (Lufia2SpanReadProgressChanged(dynamic_epoch))
                progress = 7;
            Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
            Lufia2SpanFetch(registers, pc + 14u, 2u, true);
            const bool darken = registers->n;
            Lufia2SpanAccountInstruction(cpu, darken ? 2u : 3u);
            Lufia2SpanFetch(registers, pc + (darken ? 16u : 20u), 2u, true);
            Lufia2DecompApplyOperand(registers, 0xa9u, darken ? 0xc0u : 0x40u, true);
            Lufia2SpanAccountInstruction(cpu, 2u);
            cycles += darken ? 7u : 8u;
            instructions += 3;
            if (darken) {
                Lufia2SpanFetch(registers, pc + 18u, 2u, true);
                Lufia2SpanAccountInstruction(cpu, 3u);
                cycles += 3u;
                ++instructions;
            }
        }
    }
    Lufia2SpanFetch(registers, pc + 22u, 2u, true);
    registers->write(registers->mem, 0x13u, (uint8_t)registers->a);
    registers->pc = 0x995fu;
    registers->cyclesUsed = 3u;
    Lufia2SpanAccountInstruction(cpu, 3u);
    ++instructions;
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = instructions;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    *tail_steps = progress ? instructions - progress : 1 - instructions;
    return cycles + 3u;
}

int Lufia2DecompRunBrightnessCommandApply(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                               uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    const uint32_t destination = ((uint32_t)registers->db << 16) + 0x1bf1u + registers->x;
    if ((pc != 0x819865u && pc != 0x81995fu) || opcode != 0x9du || registers->e ||
        !registers->mf || registers->xf || registers->x > 0xffu ||
        registers->sp < 0x1f04u || registers->sp > 0x1fffu || !Lufia2DecompIsWramByte(destination) ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 16u)
        return 0;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 7u, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, "\xf1\x1b\x5a\x20\x96\xb3", 6u))
        return 0;

    Lufia2SpanFetch(registers, pc, 3u, false);
    registers->write(registers->mem, destination, (uint8_t)registers->a);
    Lufia2SpanAccountInstruction(cpu, 6u);
    long progress = Lufia2SpanProgressChanged(dynamic_epoch, write_epoch) ? 1 : 0;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    Lufia2SpanFetch(registers, pc + 3u, 1u, true);
    registers->write(registers->mem, registers->sp--, (uint8_t)(registers->y >> 8));
    registers->write(registers->mem, registers->sp--, (uint8_t)registers->y);
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 2;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    Lufia2SpanFetch(registers, pc + 4u, 3u, true);
    const uint16_t return_address = (uint16_t)(pc + 6u);
    registers->write(registers->mem, registers->sp--, (uint8_t)(return_address >> 8));
    registers->write(registers->mem, registers->sp--, (uint8_t)return_address);
    registers->pc = 0xb396u;
    registers->cyclesUsed = 6u;
    Lufia2SpanAccountInstruction(cpu, 6u);
    if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
        progress = 3;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    *tail_steps = progress ? 3 - progress : -2;
    return 16;
}

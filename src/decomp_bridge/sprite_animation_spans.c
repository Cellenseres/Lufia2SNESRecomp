#include "rom_code_guard.h"
#include "sprite_render_spans.h"

#include "native_span_support.h"

int Lufia2DecompRunSpriteFrameCall(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    const bool wait_call = pc == 0x868b68u;
    if ((!wait_call && pc != 0x868b5cu && pc != 0x868b60u && pc != 0x868b64u) ||
        opcode != (wait_call ? 0xa9u : 0x22u) ||
        registers->e || !registers->mf || registers->xf || (wait_call && registers->dp) ||
        registers->sp < (wait_call ? 0x1f02u : 0x1f03u) || registers->sp > 0x1fffu ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < (wait_call ? 11u : 8u))
        return 0;

    const uint16_t target = wait_call ? 0x8b48u : pc == 0x868b5cu ? 0x8b73u :
        pc == 0x868b60u ? 0x8bcfu : 0x8bf5u;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, wait_call ? 7u : 4u, &offset);
    if (!cart)
        return 0;
    if (wait_call ? Lufia2CodeDiffers(cart, offset + 1u, "\x80\x85\x72\x20\x48\x8b", 6u) != 0 :
        (Lufia2CodeByteDiffers(cart, offset + 1u, (uint8_t)target) || Lufia2CodeByteDiffers(cart, offset + 2u, target >> 8) ||
         Lufia2CodeByteDiffers(cart, offset + 3u, 0x86u)))
        return 0;

    bool flag_progress = false;
    if (wait_call) {
        Lufia2SpanFetch(registers, pc, 2u, false);
        Lufia2DecompApplyOperand(registers, 0xa9u, 0x80u, true);
        Lufia2SpanAccountInstruction(cpu, 2u);

        Lufia2SpanFetch(registers, pc + 2u, 2u, true);
        registers->write(registers->mem, 0x72u, 0x80u);
        Lufia2SpanAccountInstruction(cpu, 3u);
        flag_progress = Lufia2SpanProgressChanged(dynamic_epoch, write_epoch);
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    }

    const uint32_t call_site = wait_call ? pc + 4u : pc;
    const uint16_t return_address = (uint16_t)(call_site + (wait_call ? 2u : 3u));
    Lufia2SpanFetch(registers, call_site, wait_call ? 3u : 4u, wait_call);
    if (!wait_call)
        registers->write(registers->mem, registers->sp--, registers->k);
    registers->write(registers->mem, registers->sp--, (uint8_t)(return_address >> 8));
    registers->write(registers->mem, registers->sp--, (uint8_t)return_address);
    registers->pc = target;
    registers->cyclesUsed = wait_call ? 6u : 8u;
    Lufia2SpanAccountInstruction(cpu, registers->cyclesUsed);
    *tail_steps = !wait_call || Lufia2SpanProgressChanged(dynamic_epoch, write_epoch) ? 0 : flag_progress ? 1 : -2;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    return wait_call ? 11 : 8;
}

int Lufia2DecompRunSpriteAnimateBoundary(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                      uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    const bool entering = pc == 0x868b73u;
    if ((!entering && pc != 0x868b84u) || opcode != (entering ? 0xe2u : 0xc2u) ||
        registers->e || !registers->mf ||
        (!entering && (registers->sp < 0x1f00u || registers->sp > 0x1ffcu)) ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < (entering ? 5u : 9u))
        return 0;

    unsigned offset;
    const unsigned length = entering ? 4u : 3u;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, length, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, entering ? "\x10\xa2\x00" : "\x10\x6b", length - 1u))
        return 0;

    Lufia2SpanFetch(registers, pc, 2u, false);
    const uint8_t status = interp816_getFlags(registers);
    interp816_setFlags(registers, entering ? status | 0x10u : status & ~0x10u);
    Lufia2SpanAccountInstruction(cpu, 3u);
    if (entering) {
        Lufia2SpanFetch(registers, pc + 2u, 2u, true);
        Lufia2DecompApplyOperand(registers, 0xa2u, 0u, true);
        registers->pc = 0x8b77u;
        registers->cyclesUsed = 2u;
        Lufia2SpanAccountInstruction(cpu, 2u);
        *tail_steps = -1;
        return 5;
    }

    Lufia2SpanFetch(registers, pc + 2u, 1u, true);
    uint16_t address = registers->read(registers->mem, ++registers->sp);
    address |= (uint16_t)registers->read(registers->mem, ++registers->sp) << 8;
    registers->k = registers->read(registers->mem, ++registers->sp);
    registers->pc = (uint16_t)(address + 1u);
    registers->cyclesUsed = 6u;
    Lufia2SpanAccountInstruction(cpu, 6u);
    *tail_steps = Lufia2SpanReadProgressChanged(dynamic_epoch) ? 0 : -1;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    return 9;
}

int Lufia2DecompRunSpriteAnimationFramePointer(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                          uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    const uint32_t bank = (uint32_t)registers->db << 16;
    if (pc != 0x868ba6u || opcode != 0xb7u || registers->e || !registers->mf ||
        !registers->xf || registers->dp || registers->x >= 48u || registers->y > 255u ||
        !cpu->ram || cpu->ram != g_snes->ram || !Lufia2DecompIsWramByte(bank | 0x1387u) ||
        registers->waiting || registers->stopped || registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 30u)
        return 0;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 15u, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, "\x5d\x9d\x28\x13\x85\x60\xc8\xb7"
        "\x5d\x9d\x58\x13\x85\x61", 14u))
        return 0;

    const uint32_t pointer = cpu->ram[0x5du] | ((uint32_t)cpu->ram[0x5eu] << 8) |
        ((uint32_t)cpu->ram[0x5fu] << 16);
    for (unsigned byte = 0; byte < 2u; ++byte) {
        const uint32_t address = (pointer + (uint8_t)(registers->y + byte)) & 0xffffffu;
        if (!Lufia2DecompIsLoRomDataByte(cart, address) && !Lufia2DecompIsWramByte(address))
            return 0;
    }

    long progress = 0;
    for (unsigned byte = 0; byte < 2u; ++byte) {
        const uint32_t site = pc + 8u * byte;
        Lufia2SpanFetch(registers, site, 2u, byte != 0u);
        uint32_t address = Lufia2DecompReadData(registers, 0x5du, 0x5eu, true);
        address |= (uint32_t)registers->read(registers->mem, 0x5fu) << 16;
        const uint8_t value = registers->read(registers->mem, (address + registers->y) & 0xffffffu);
        Lufia2DecompApplyOperand(registers, 0xa9u, value, true);
        Lufia2SpanAccountInstruction(cpu, 6u);
        if (Lufia2SpanReadProgressChanged(dynamic_epoch))
            progress = 1u + 4u * byte;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

        Lufia2SpanFetch(registers, site + 2u, 3u, true);
        registers->write(registers->mem, bank | (0x1328u + 0x30u * byte + registers->x), value);
        Lufia2SpanAccountInstruction(cpu, 5u);
        if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
            progress = 2u + 4u * byte;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

        Lufia2SpanFetch(registers, site + 5u, 2u, true);
        registers->write(registers->mem, 0x60u + byte, value);
        Lufia2SpanAccountInstruction(cpu, 3u);
        if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
            progress = 3u + 4u * byte;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

        if (!byte) {
            Lufia2SpanFetch(registers, site + 7u, 1u, true);
            Lufia2DecompApplyOperand(registers, 0xa0u, (uint8_t)(registers->y + 1u), true);
            Lufia2SpanAccountInstruction(cpu, 2u);
        }
    }
    registers->pc = 0x8bb5u;
    registers->cyclesUsed = 3u;
    *tail_steps = progress ? 7 - progress : -6;
    return 30;
}

int Lufia2DecompRunSpriteAnimationMarker(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                    uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    if (pc != 0x868bb5u || opcode != 0xa7u || registers->e || !registers->mf || registers->dp ||
        !cpu->ram || cpu->ram != g_snes->ram || registers->waiting || registers->stopped ||
        registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < 15u)
        return 0;
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, 10u, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, "\x60\xc9\xfe\xf0\x08\xc9\xff\xf0\x09", 9u))
        return 0;

    const uint32_t pointer = cpu->ram[0x60u] | ((uint32_t)cpu->ram[0x61u] << 8) |
        ((uint32_t)cpu->ram[0x62u] << 16);
    if (!Lufia2DecompIsLoRomDataByte(cart, pointer) && !Lufia2DecompIsWramByte(pointer))
        return 0;

    Lufia2SpanFetch(registers, pc, 2u, false);
    uint32_t address = Lufia2DecompReadData(registers, 0x60u, 0x61u, true);
    address |= (uint32_t)registers->read(registers->mem, 0x62u) << 16;
    const uint8_t marker = registers->read(registers->mem, address);
    Lufia2DecompApplyOperand(registers, 0xa9u, marker, true);
    Lufia2SpanAccountInstruction(cpu, 6u);
    const bool progress = Lufia2SpanReadProgressChanged(dynamic_epoch);
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    unsigned sentinel = 0;
    for (;;) {
        const uint32_t compare_site = pc + 2u + 4u * sentinel;
        Lufia2SpanFetch(registers, compare_site, 2u, true);
        Lufia2DecompApplyOperand(registers, 0xc9u, 0xfeu + sentinel, true);
        Lufia2SpanAccountInstruction(cpu, 2u);

        Lufia2SpanFetch(registers, compare_site + 2u, 2u, true);
        registers->cyclesUsed = registers->z ? 3u : 2u;
        Lufia2SpanAccountInstruction(cpu, registers->cyclesUsed);
        if (registers->z || sentinel)
            break;
        ++sentinel;
    }
    registers->pc = registers->z ? (uint16_t)(0x8bc3u + 5u * sentinel) : 0x8bbfu;
    const long executed = 3 + 2 * sentinel;
    *tail_steps = progress ? executed - 1 : 1 - executed;
    return 8u + 4u * sentinel + registers->cyclesUsed;
}

int Lufia2DecompRunSpriteAnimationFinish(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                    uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    const bool set_timer = pc == 0x868bbfu;
    const bool previous_frame = pc == 0x868bc3u;
    const uint32_t bank = (uint32_t)registers->db << 16;
    const uint32_t destination = bank | ((set_timer ? 0x1478u : 0x1448u) + registers->x);
    if ((!set_timer && !previous_frame && pc != 0x868bc8u) ||
        opcode != (set_timer ? 0x9du : previous_frame ? 0xdeu : 0x9eu) ||
        registers->e || !registers->mf || !registers->xf || registers->x >= 48u ||
        (set_timer && (registers->sp < 0x1f00u || registers->sp > 0x1ffdu)) ||
        !Lufia2DecompIsWramByte(destination) || registers->waiting || registers->stopped ||
        registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < (set_timer ? 11u : 10u))
        return 0;

    unsigned offset;
    const unsigned length = set_timer ? 4u : previous_frame ? 5u : 7u;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, length, &offset);
    const char *signature = set_timer ? "\x78\x14\x60" :
        previous_frame ? "\x48\x14\x80\xd9" : "\x48\x14\xa0\x00\x80\xd7";
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, signature, length - 1u))
        return 0;

    Lufia2SpanFetch(registers, pc, 3u, false);
    if (previous_frame)
        Lufia2DecompModifyWram(registers, 0xdeu, destination, destination + 1u, false);
    else
        registers->write(registers->mem, destination, set_timer ? (uint8_t)registers->a : 0u);
    Lufia2SpanAccountInstruction(cpu, previous_frame ? 7u : 5u);
    const bool progress = Lufia2SpanProgressChanged(dynamic_epoch, write_epoch);
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    if (set_timer) {
        Lufia2SpanNearReturn(registers, cpu, pc + 3u);
        *tail_steps = Lufia2SpanReadProgressChanged(dynamic_epoch) ? 0 : progress ? 1 : -1;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
        return 11;
    }

    if (!previous_frame) {
        Lufia2SpanFetch(registers, pc + 3u, 2u, true);
        Lufia2DecompApplyOperand(registers, 0xa0u, 0u, true);
        Lufia2SpanAccountInstruction(cpu, 2u);
    }
    Lufia2SpanFetch(registers, pc + (previous_frame ? 3u : 5u), 2u, true);
    registers->pc = previous_frame ? 0x8ba1u : 0x8ba6u;
    registers->cyclesUsed = 3u;
    Lufia2SpanAccountInstruction(cpu, 3u);
    const long trailing = previous_frame ? 1 : 2;
    *tail_steps = progress ? trailing : -trailing;
    return 10;
}

int Lufia2DecompRunSpriteAnimationSlotSeed(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
                                      uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps) {
    const bool load_script = pc == 0x868b8du;
    const uint32_t bank = (uint32_t)registers->db << 16;
    const uint32_t slot_frame = bank | (0x1448u + registers->x);
    if ((!load_script && pc != 0x868ba1u) || opcode != 0xbdu || registers->e ||
        !registers->mf || !registers->xf || registers->dp || registers->x >= 48u ||
        !Lufia2DecompIsWramByte(slot_frame) || registers->waiting || registers->stopped ||
        registers->irqWanted || registers->nmiWanted ||
        BufferSpanCycleBudget(cpu, *lufia2_native_span_timing.deadline) < (load_script ? 42u : 8u))
        return 0;
    unsigned offset;
    const unsigned length = load_script ? 25u : 5u;
    const Cart *cart = Lufia2DecompPlainRomOpcode(registers, pc, opcode, length, &offset);
    const char *signature = load_script ? "\xc8\x12\x85\x5d\xbd\xf8\x12\x85\x5e\xbd\x38\x12"
        "\x85\x5f\x85\x62\xfe\x48\x14\xbd\x48\x14\x0a\xa8" : "\x48\x14\x0a\xa8";
    if (!cart || Lufia2CodeDiffers(cart, offset + 1u, signature, length - 1u))
        return 0;

    unsigned cycles = 0;
    long progress = 0;
    if (load_script) {
        static const uint16_t script_field[] = {0x12c8u, 0x12f8u, 0x1238u};
        for (unsigned byte = 0; byte < 3u; ++byte) {
            const uint32_t site = pc + 5u * byte;
            const uint32_t source = script_field[byte] + registers->x;
            Lufia2SpanFetch(registers, site, 3u, byte != 0u);
            const uint8_t value = registers->read(registers->mem, bank | source);
            Lufia2DecompApplyOperand(registers, 0xa9u, value, true);
            const unsigned load_cycles = 4u + ((source >> 8) != (script_field[byte] >> 8));
            Lufia2SpanAccountInstruction(cpu, load_cycles);
            cycles += load_cycles;
            if (Lufia2SpanReadProgressChanged(dynamic_epoch))
                progress = 1u + 2u * byte;
            Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

            Lufia2SpanFetch(registers, site + 3u, 2u, true);
            registers->write(registers->mem, 0x5du + byte, value);
            Lufia2SpanAccountInstruction(cpu, 3u);
            cycles += 3u;
            if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
                progress = 2u + 2u * byte;
            Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
        }
        Lufia2SpanFetch(registers, 0x868b9cu, 2u, true);
        registers->write(registers->mem, 0x62u, (uint8_t)registers->a);
        Lufia2SpanAccountInstruction(cpu, 3u);
        cycles += 3u;
        if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
            progress = 7;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

        Lufia2SpanFetch(registers, 0x868b9eu, 3u, true);
        Lufia2DecompModifyWram(registers, 0xfeu, slot_frame, slot_frame + 1u, false);
        Lufia2SpanAccountInstruction(cpu, 7u);
        cycles += 7u;
        if (Lufia2SpanProgressChanged(dynamic_epoch, write_epoch))
            progress = 8;
        Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);
    }

    Lufia2SpanFetch(registers, 0x868ba1u, 3u, load_script);
    const uint8_t frame = registers->read(registers->mem, slot_frame);
    Lufia2DecompApplyOperand(registers, 0xa9u, frame, true);
    Lufia2SpanAccountInstruction(cpu, 4u);
    if (Lufia2SpanReadProgressChanged(dynamic_epoch))
        progress = load_script ? 9 : 1;
    Lufia2SpanSyncProgress(cpu, &dynamic_epoch, &write_epoch);

    Lufia2SpanFetch(registers, 0x868ba4u, 1u, true);
    registers->c = (frame & 0x80u) != 0u;
    Lufia2DecompApplyOperand(registers, 0xa9u, (uint8_t)(frame << 1), true);
    Lufia2SpanAccountInstruction(cpu, 2u);

    Lufia2SpanFetch(registers, 0x868ba5u, 1u, true);
    Lufia2DecompApplyOperand(registers, 0xa0u, (uint8_t)registers->a, true);
    registers->pc = 0x8ba6u;
    registers->cyclesUsed = 2u;
    Lufia2SpanAccountInstruction(cpu, 2u);
    const long executed = load_script ? 11 : 3;
    *tail_steps = progress ? executed - progress : 1 - executed;
    return cycles + 8u;
}

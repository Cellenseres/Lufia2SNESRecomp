#include "battle_queue_transfer.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include <string.h>

#include "native_rom_control.h"
#include "native_span_bus.h"

static void RunBattleQueueOpcode(CpuState *cpu, Interp816 *registers, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint8_t opcode,
    unsigned cycles, int (*run)(Interp816 *, uint32_t, uint8_t)) {
    lufia2_direct_continuation_runtime.run_boundary(cpu, registers, *pc, opcode, cycles,
        steps, write_epoch, dynamic_epoch, run);
    *pc = ((uint32_t)registers->k << 16) | registers->pc;
    ++*steps;
}

bool Lufia2RunBattleQueueSearch(bool (*owns_hook)(uint32_t, InterpPreOpcodeHook), CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x0085ecdbu;
    if (*pc != entry || cpu->PB != 0x85u || (cpu->DB != 0x97u && cpu->DB != 0x7eu) ||
        cpu->emulation || cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    static const uint8_t signature[] = {0xa0u, 0u, 0u, 0xbeu, 0x8fu, 0x1au, 0xf0u, 0x0cu};
    static const struct { uint8_t offset, length, cycles; } timing[] = {
        {0u, 3u, 3u}, {3u, 3u, 5u}, {6u, 2u, 2u}
    };
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset, signature, sizeof signature))
        return false;
    for (unsigned index = 0u; index < sizeof timing / sizeof timing[0]; ++index) {
        const unsigned position = timing[index].offset;
        const uint32_t site = entry + position;
        if (*pc != site)
            return false;
        /* The row hook can become eligible after LDY. */
        if (site == 0x0085ecdeu &&
            lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, owns_hook)) {
            return lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result);
        }
        if (!lufia2_direct_continuation_runtime.boundary_ready(cpu, site, timing[index].length, *steps, cap))
            return false;
        const uint8_t opcode = signature[position];
        registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        RunBattleQueueOpcode(cpu, &registers, pc, steps, write_epoch, dynamic_epoch,
            opcode, timing[index].cycles + (opcode == 0xf0u && cpu->_flag_Z), Lufia2DecompRunNativeRomControl);
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

static int RunBattleQueueRtl(Interp816 *registers, uint32_t pc, uint8_t opcode) {
    return Lufia2DecompRunReturn(registers, pc, opcode, true, false, false);
}

void Lufia2RunBattleQueueReturn(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch) {
    const uint32_t site = 0x0085ecefu;
    if (*pc != site || cpu->PB != 0x85u || cpu->m_flag || cpu->x_flag || !cpu->ram ||
        cpu->S > 0x1ffcu || lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 3u) ||
        !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 1u, *steps, cap) ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x00859dd9u)
        return;
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
    unsigned offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, site, 0x6bu, 1u, &offset))
        return;
    RunBattleQueueOpcode(cpu, &registers, pc, steps, write_epoch, dynamic_epoch,
        0x6bu, 6u, RunBattleQueueRtl);
}

bool Lufia2RunBattleFirstUpload(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x00859ddau;
    if (*pc != entry || cpu->PB != 0x85u || (cpu->DB != 0x97u && cpu->DB != 0x7eu) ||
        cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D || cpu->Y > 90u || cpu->Y % 6u)
        return false;
    static const uint8_t signature[] = {
        0xa9u, 0x00u, 0x2cu, 0x99u, 0x91u, 0x1au,
        0xa9u, 0x00u, 0x5eu, 0x99u, 0x93u, 0x1au,
        0xa9u, 0x00u, 0x03u, 0x99u, 0x8fu, 0x1au,
    };
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset, signature, sizeof signature))
        return false;
    for (unsigned position = 0u; position < sizeof signature; position += 3u) {
        const uint32_t site = entry + position;
        if (*pc != site || !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 3u, *steps, cap))
            return false;
        const uint8_t opcode = signature[position];
        registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        RunBattleQueueOpcode(cpu, &registers, pc, steps, write_epoch, dynamic_epoch,
            opcode, opcode == 0x99u ? 7u : 3u, Lufia2DecompRunNativeRomControl);
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

int Lufia2RunBattleSecondUploadJsl(Interp816 *registers, uint32_t pc, uint8_t opcode) {
    return Lufia2DecompRunDirectCallWithWidths(registers, pc, opcode, 0x0085ecdbu, true, false, false);
}

bool Lufia2RunBattleQueueRows(const BattleQueueTransferHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc == 0x85ecdbu &&
        !lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->owns_hook)) {
        static const DirectRomStep first_row = {0x85ecdbu, 0u, 0xa0u, 3u, 3u};
        if (host->run_tail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &first_row, 1u))
            return true;
    }
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    for (unsigned boundary = 0u; boundary < 32u && *pc != 0x85ecefu; ++boundary) {
        const uint32_t site = *pc;
        if ((site == 0x85ecdeu || site == 0x85ece3u) &&
            lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->owns_hook)) {
            if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            continue;
        }
        if (site == 0x85ecdeu) {
            static const DirectRomStep read_length = {0x85ecdeu, 0x1a8fu, 0xbeu, 3u, 5u};
            if (cpu->Y > 0x5au || cpu->Y % 6u)
                return false;
            if (host->run_tail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &read_length, 1u))
                return true;
            if (*pc != 0x85ece1u)
                return false;
            const DirectRomStep free_slot = {0x85ece1u, 0x0cu, 0xf0u, 2u, 2u + cpu->_flag_Z};
            if (host->run_tail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &free_slot, 1u))
                return true;
            if (*pc != site)
                continue;
            return false;
        }
        if (site != 0x85ece3u || cpu->Y > 0x5au || cpu->Y % 6u)
            return false;
        static const DirectRomStep next_row[] = {
            {0x85ece3u, 0u, 0xc8u, 1u, 2u}, {0x85ece4u, 0u, 0xc8u, 1u, 2u},
            {0x85ece5u, 0u, 0xc8u, 1u, 2u}, {0x85ece6u, 0u, 0xc8u, 1u, 2u},
            {0x85ece7u, 0u, 0xc8u, 1u, 2u}, {0x85ece8u, 0u, 0xc8u, 1u, 2u},
            {0x85ece9u, 0x60u, 0xc0u, 3u, 3u},
        };
        if (host->run_tail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                next_row, sizeof next_row / sizeof next_row[0]))
            return true;
        if (*pc != 0x85ececu)
            return false;
        const DirectRomStep repeat = {0x85ececu, 0xf0u, 0xd0u, 2u, 2u + !cpu->_flag_Z};
        if (host->run_tail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &repeat, 1u))
            return true;
        if (*pc != 0x85ecdeu)
            return false;
    }
    return false;
}


static DirectFieldCallFlow RunBattleUploadQueue(const BattleQueueTransferHost *queue, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (Lufia2RunBattleQueueRows(queue, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return DIRECT_FIELD_CALL_FINISHED;
    static const DirectRomStep queue_return = {0x85ecefu, 0u, 0x6bu, 1u, 6u};
    if (*pc != queue_return.site || lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 3u))
        return DIRECT_FIELD_CALL_DECLINED;
    if (queue->run_tail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &queue_return, 1u))
        return DIRECT_FIELD_CALL_FINISHED;
    return DIRECT_FIELD_CALL_NEXT;
}

bool Lufia2ResumeSecondBattleQueue(const BattleQueueUploadHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    if ((*pc != 0x85ecdeu && *pc != 0x85ece3u && *pc != 0x85ecefu) ||
        !cpu->ram || (stack != 0x1fd2u && stack != 0x1fd5u && stack != 0x1fd6u) ||
        cpu->PB != 0x85u || (cpu->DB != 0x97u && cpu->DB != 0x7eu) ||
        cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x859defu)
        return false;
    if (stack == 0x1fd5u &&
        (Lufia2DecompStackLongReturn(cpu->ram + stack + 4u) != 0x81ccdeu ||
         cpu->ram[stack + 7u] != 0xbfu || cpu->ram[stack + 8u] != 0xcau ||
         timing->owner_crossed(stack + 6u)))
        return false;
    const DirectFieldCallFlow queued = RunBattleUploadQueue(host->queue, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
    if (queued != DIRECT_FIELD_CALL_NEXT)
        return queued == DIRECT_FIELD_CALL_FINISHED;
    if (*pc != 0x859df0u || cpu->S != stack + 3u || cpu->Y > 0x5au || cpu->Y % 6u ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != 0x81ccdeu)
        return false;
    if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->owns_display_hook)) {
        static const DirectRomStep upload[] = {
            {0x859df0u, 0x3400u, 0xa9u, 3u, 3u}, {0x859df3u, 0x1a91u, 0x99u, 3u, 7u},
            {0x859df6u, 0x0a00u, 0xa9u, 3u, 3u}, {0x859df9u, 0x1a93u, 0x99u, 3u, 7u},
            {0x859dfcu, 0x0400u, 0xa9u, 3u, 3u}, {0x859dffu, 0x1a8fu, 0x99u, 3u, 7u},
            {0x859e02u, 0x20u, 0xe2u, 2u, 3u},
        };
        if (host->queue->run_tail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                upload, sizeof upload / sizeof upload[0]))
            return true;
    }
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    static const DirectRomStep upload_return = {0x859e04u, 0u, 0x6bu, 1u, 6u};
    if (*pc != upload_return.site || timing->owner_crossed(cpu->S + 3u))
        return false;
    if (host->queue->run_tail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &upload_return, 1u))
        return true;
    if (*pc != 0x81ccdfu || cpu->S != stack + 6u || !cpu->m_flag || cpu->x_flag)
        return false;
    const DirectFieldCallFlow drawn = timing->run_call(cpu, pc, 0x81d9d0u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, host->frame_opcode);
    if (drawn == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (drawn != DIRECT_FIELD_CALL_NEXT || *pc != 0x81cce2u || !cpu->m_flag)
        return false;
    static const DirectRomStep redraw[] = {
        {0x81cce2u, 0xffu, 0xa9u, 2u, 2u},
        {0x81cce4u, 0x0012f3u, 0x8fu, 4u, 5u},
    };
    if (host->queue->run_tail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            redraw, sizeof redraw / sizeof redraw[0]))
        return true;
    if (*pc != 0x81cce8u)
        return false;
    const DirectFieldCallFlow frame = timing->run_call(cpu, pc, 0x85ec81u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, host->frame_opcode);
    if (frame == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (host->resume_owner && frame == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x85ec81u &&
        host->resume_owner(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (host->resume_upkeep && frame == DIRECT_FIELD_CALL_HANDOFF &&
        (*pc == 0x85ec85u || (stack == 0x1fd5u && *pc == 0x85ec81u)) &&
        (cpu->DB == 0x97u || cpu->DB == 0x7eu) &&
        host->resume_upkeep(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
            result, stack + 3u, 0x81ccebu, cpu->DB))
        return true;
    if (host->owns_frame_decision && frame == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x85ec8fu && cpu->S == stack + 3u &&
        cpu->PB == 0x85u && cpu->m_flag && !cpu->D &&
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == 0x81ccebu) {
        if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->owns_frame_decision)) {
            static const DirectRomStep clear_request[] = {
                {0x85ec8fu, 0u, 0x7bu, 1u, 2u},
                {0x85ec90u, 0x0012f3u, 0x8fu, 4u, 5u},
            };
            if (host->queue->run_tail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                    clear_request, sizeof clear_request / sizeof clear_request[0]))
                return true;
        }
    }
    if (host->owns_counter_wait && frame == DIRECT_FIELD_CALL_HANDOFF) {
        while (*pc == 0x85ec94u || *pc == 0x85ec96u || *pc == 0x85ec98u) {
            if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->owns_counter_wait))
                break;
        }
    }
    return timing->finish_wait(cpu, *pc, *steps, cap, result);
}

bool Lufia2ResumeTargetDisplayUpload(const BattleQueueUploadHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint32_t site = *pc;
    const bool confirmation = site == 0x81d7cdu;
    const bool first = site == 0x81d640u || confirmation;
    const uint16_t stack = cpu->S;
    if (!cpu->ram || (!first && site != 0x81d644u) ||
        (stack != 0x1fd1u && stack != 0x1fd4u && stack != 0x1fd5u) ||
        cpu->PB != 0x81u || cpu->DB != 0x7eu || cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    if (stack == 0x1fd4u && (cpu->ram[stack + 8u] != 0xbfu || cpu->ram[stack + 9u] != 0xcau ||
            timing->owner_crossed(stack + 9u)))
        return false;
    if ((confirmation || stack == 0x1fd5u) && !Lufia2BattleTargetNameFrameCaller(cpu, stack))
        return false;
    const uint32_t target = first ? 0x859cc0u : 0x859c64u;
    const DirectFieldCallFlow call = timing->run_call(cpu, pc, target, 3u,
        steps, cap, write_epoch, dynamic_epoch, result,
        confirmation ? Lufia2DecompRunRomCall : host->frame_opcode);
    if (confirmation && call == DIRECT_FIELD_CALL_NEXT)
        cpu->PB = 0x81u;
    if (call == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (call != DIRECT_FIELD_CALL_HANDOFF || *pc != 0x85ecdbu || cpu->S != stack - 6u ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) != target + 3u ||
        Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 4u) != site + 3u)
        return false;
    const DirectFieldCallFlow queued = RunBattleUploadQueue(host->queue, cpu, pc, steps, cap,
        write_epoch, dynamic_epoch, result);
    if (queued != DIRECT_FIELD_CALL_NEXT)
        return queued == DIRECT_FIELD_CALL_FINISHED;
    const uint32_t staging = target + 4u;
    const uint32_t finish = staging + 18u;
    if (*pc != staging || cpu->S != stack - 3u || cpu->Y > 0x5au || cpu->Y % 6u)
        return false;
    if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->owns_display_hook) &&
        timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, staging, finish))
        return true;
    if (timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != finish || timing->owner_crossed(cpu->S + 3u))
        return false;
    const DirectRomStep upload_return = {finish, 0u, 0x6bu, 1u, 6u};
    return host->queue->run_tail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &upload_return, 1u);
}
#endif

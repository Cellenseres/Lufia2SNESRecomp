#include "battle_upload_requests.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include <string.h>

#include "boundary_opcode.h"
#include "direct_continuation_runtime.h"
#include "native_rom_control.h"
#include "native_span_bus.h"

static void RunBattleUploadOpcode(CpuState *cpu, Interp816 *registers, uint32_t *pc,
    uint32_t site, long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, uint8_t opcode,
    unsigned cycles, int (*run)(Interp816 *, uint32_t, uint8_t)) {
    lufia2_direct_continuation_runtime.run_boundary(cpu, registers, site, opcode, cycles,
        steps, write_epoch, dynamic_epoch, run);
    *pc = ((uint32_t)registers->k << 16) | registers->pc;
    ++*steps;
}

static const uint32_t battle_layer_uploads[] = {
    0x859bdau, 0x859bf1u, 0x859af4u, 0x859c08u,
};

static int RunBattleLayerUploadCall(Interp816 *registers, uint32_t site, uint8_t opcode) {
    const unsigned layer = (site - 0x818b36u) / 15u;
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode,
        battle_layer_uploads[layer], true, false, false);
}

static int RunBattleLayerUploadReturn(Interp816 *registers, uint32_t site, uint8_t opcode) {
    return Lufia2DecompRunReturn(registers, site, opcode, true, false, false);
}

static bool ResumeBattleLayerUpload(const BattleUploadRequestsHost *host, CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result, unsigned layer) {
    const uint32_t target = battle_layer_uploads[layer];
    const uint32_t widen = 0x818b34u + 15u * layer;
    const uint32_t narrow = widen + 6u;
    const uint16_t parent = cpu->S;
    if (*pc != widen || cpu->PB != 0x81u || !cpu->m_flag || cpu->x_flag ||
        parent < 0x1f06u || parent > 0x1fffu)
        return false;
    for (unsigned phase = 0u; phase < 2u; ++phase) {
        const uint32_t site = phase ? narrow : widen;
        const uint8_t opcode = phase ? 0xe2u : 0xc2u;
        if (*pc != site || cpu->m_flag == (phase != 0u) || cpu->x_flag ||
            !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, 2u, *steps, cap))
            return false;
        Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        unsigned offset;
        if (layer != 0u || !lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                host->command_input_owned)) {
            const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, 2u, &offset);
            if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 0x20u) || BoundarySkipsInstruction(&registers))
                return false;
            RunBattleUploadOpcode(cpu, &registers, pc, site, steps, write_epoch, dynamic_epoch,
                opcode, 3u, Lufia2DecompRunNativeRomControl);
        }
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (phase)
            break;

        const DirectFieldCallFlow flow = lufia2_direct_continuation_runtime.run_call(cpu, pc, target, 3u, steps,
            cap, write_epoch, dynamic_epoch, result, RunBattleLayerUploadCall);
        if (flow == DIRECT_FIELD_CALL_FINISHED || lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (flow == DIRECT_FIELD_CALL_NEXT)
            continue;
        if (host->queue_rows && flow == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x85ecdbu &&
            cpu->ram && cpu->S == parent - 6u && cpu->PB == 0x85u &&
            cpu->DB == 0x7eu && !cpu->m_flag && !cpu->x_flag &&
            Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == target + 3u &&
            Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 4u) + 1u == narrow) {
            if (host->queue_rows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc != 0x85ecefu || lufia2_direct_continuation_runtime.owner_crossed(cpu->S + 3u) ||
                !lufia2_direct_continuation_runtime.boundary_ready(cpu, *pc, 1u, *steps, cap))
                return false;
            registers = lufia2_direct_continuation_runtime.make_registers(cpu, *pc);
            if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0x6bu, 1u, &offset) ||
                BoundarySkipsInstruction(&registers))
                return false;
            RunBattleUploadOpcode(cpu, &registers, pc, *pc, steps, write_epoch, dynamic_epoch,
                0x6bu, 6u, RunBattleLayerUploadReturn);
            if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                return true;
        }
        if (flow != DIRECT_FIELD_CALL_HANDOFF || layer == 2u || *pc != target + 4u ||
            !cpu->ram || cpu->S != parent - 3u || cpu->PB != 0x85u ||
            cpu->DB != 0x7eu || cpu->m_flag || cpu->x_flag ||
            Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) + 1u != narrow)
            return false;
        for (unsigned index = 0u; index < 7u; ++index) {
            const uint32_t transfer = target + 4u + 3u * index;
            const bool returning = index == 6u;
            const uint8_t op = returning ? 0x6bu : (index & 1u) ? 0x99u : 0xa9u;
            if (*pc != transfer || (returning && lufia2_direct_continuation_runtime.owner_crossed(parent)) ||
                !lufia2_direct_continuation_runtime.boundary_ready(cpu, transfer, returning ? 1u : 3u, *steps, cap))
                return false;
            registers = lufia2_direct_continuation_runtime.make_registers(cpu, transfer);
            registers.write_word = host->write_word;
            if (!Lufia2DecompPlainRomOpcode(&registers, transfer, op, returning ? 1u : 3u, &offset) ||
                BoundarySkipsInstruction(&registers))
                return false;
            RunBattleUploadOpcode(cpu, &registers, pc, transfer, steps, write_epoch, dynamic_epoch,
                op, returning ? 6u : (index & 1u) ? 7u : 3u, returning ?
                    RunBattleLayerUploadReturn : host->display_opcode);
            if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                return true;
        }
    }
    return false;
}

bool Lufia2RunBattleUploadRequests(const BattleUploadRequestsHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x818b2du || cpu->PB != 0x81u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    static const uint16_t flags[] = {0x15b0u, 0x15aeu, 0x15adu, 0x15afu};
    for (unsigned layer = 0u; layer < sizeof flags / sizeof flags[0]; ++layer) {
        const uint32_t entry = 0x818b2du + 15u * layer;
        if (*pc != entry)
            return false;
        if (lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->frame_return_owned)) {
            if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                return true;
        } else {
            const uint8_t signature[] = {0xa9u, 0xffu, 0x1cu,
                (uint8_t)flags[layer], (uint8_t)(flags[layer] >> 8), 0xf0u, 8u};
            static const uint8_t lengths[] = {2u, 3u, 2u};
            static const uint8_t cycles[] = {2u, 6u, 2u};
            Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, entry);
            unsigned offset;
            const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof signature, &offset);
            if (!cart || Lufia2CodeDiffers(cart, offset, signature, sizeof signature))
                return false;
            unsigned position = 0u;
            for (unsigned index = 0u; index < sizeof lengths / sizeof lengths[0]; ++index) {
                const uint32_t site = entry + position;
                if (*pc != site || !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, lengths[index], *steps, cap))
                    return false;
                const uint8_t opcode = signature[position];
                const unsigned clocks = cycles[index] + (opcode == 0xf0u && cpu->_flag_Z);
                registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
                RunBattleUploadOpcode(cpu, &registers, pc, site, steps, write_epoch, dynamic_epoch,
                    opcode, clocks, Lufia2DecompRunNativeRomControl);
                if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
                    return true;
                position += lengths[index];
            }
        }
        if (host->display_opcode && *pc == entry + 7u && ResumeBattleLayerUpload(host, cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, layer))
            return true;
    }
    return false;
}

bool Lufia2RunBattleSpriteRefreshRequest(const BattleUploadRequestsHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x818bc1u;
    if (*pc != entry || (cpu->PB != 0x81u && cpu->PB != 0x85u) ||
        cpu->DB != 0x7eu || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    /* The paired return can leave the child bank cached until the next instruction. */
    const uint8_t return_bank = cpu->PB;
    cpu->PB = 0x81u;
    if (lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->frame_return_owned)) {
        return lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result);
    }
    cpu->PB = return_bank;

    static const uint8_t signature[] = {0xa9u, 0xffu, 0x8fu, 0xf3u, 0x12u, 0u};
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry,
        signature[0], sizeof signature, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset, signature, sizeof signature))
        return false;

    const uint32_t store = entry + 2u;
    if (!lufia2_direct_continuation_runtime.boundary_ready(cpu, entry, 2u, *steps, cap))
        return false;
    RunBattleUploadOpcode(cpu, &registers, pc, entry, steps, write_epoch, dynamic_epoch,
        0xa9u, 2u, Lufia2DecompRunNativeRomControl);
    if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (*pc != store || !lufia2_direct_continuation_runtime.boundary_ready(cpu, store, 4u, *steps, cap))
        return false;
    registers = lufia2_direct_continuation_runtime.make_registers(cpu, store);
    RunBattleUploadOpcode(cpu, &registers, pc, store, steps, write_epoch, dynamic_epoch,
        0x8fu, 5u, Lufia2DecompRunNativeRomControl);
    return lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result);
}

bool Lufia2RunBattleBackgroundFlags(const BattleUploadRequestsHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = *pc;
    const bool hold = entry == 0x818b95u;
    if ((!hold && entry != 0x818b69u) || cpu->PB != 0x81u || cpu->DB != 0x7eu ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    if (lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
            host->background_owned)) {
        return lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result);
    }
    static const uint8_t upload_signature[] = {0xadu, 0xb4u, 0x15u, 0x30u, 0x27u};
    static const uint8_t hold_signature[] = {0xadu, 0x60u, 0x12u, 0xf0u, 0x23u};
    const uint8_t *signature = hold ? hold_signature : upload_signature;
    static const uint8_t lengths[] = {3u, 2u};
    Interp816 registers = lufia2_direct_continuation_runtime.make_registers(cpu, entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, entry, signature[0], sizeof upload_signature, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset, signature, sizeof upload_signature))
        return false;

    unsigned position = 0u;
    for (unsigned index = 0u; index < sizeof lengths / sizeof lengths[0]; ++index) {
        const uint32_t site = entry + position;
        if (*pc != site || !lufia2_direct_continuation_runtime.boundary_ready(cpu, site, lengths[index], *steps, cap))
            return false;
        const unsigned clocks = index == 0u ? 4u : 2u + (hold ? cpu->_flag_Z : cpu->_flag_N);
        registers = lufia2_direct_continuation_runtime.make_registers(cpu, site);
        RunBattleUploadOpcode(cpu, &registers, pc, site, steps, write_epoch, dynamic_epoch,
            signature[position], clocks, Lufia2DecompRunNativeRomControl);
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        position += lengths[index];
    }
    return false;
}

#endif

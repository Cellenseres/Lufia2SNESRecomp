#include "battle_party_command_tiles.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "direct_continuation_runtime.h"
#include "frame_register_boundaries.h"
#include "native_rom_control.h"
#include "native_span_bus.h"

#include <string.h>

typedef struct PartyTileSetup {
    uint32_t entry;
    uint32_t first_data, last_data;
    const uint8_t *signature;
    const uint8_t *lengths, *cycles;
    unsigned signature_size, count;
} PartyTileSetup;

static bool RunPartyTileSetup(const PartyTileSetup *setup, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result, unsigned first) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    Interp816 registers = timing->make_registers(cpu, setup->entry);
    unsigned offset;
    const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, setup->entry, setup->signature[0],
        setup->signature_size, &offset);
    if (!cart || Lufia2CodeDiffers(cart, offset, setup->signature, setup->signature_size) ||
        !Lufia2DecompIsLoRomDataByte(cart, setup->first_data) ||
        !Lufia2DecompIsLoRomDataByte(cart, setup->last_data))
        return false;
    unsigned position = first ? setup->lengths[0] : 0u;
    for (unsigned index = first; index < setup->count; ++index) {
        const uint32_t site = setup->entry + position;
        if (*pc != site || !timing->boundary_ready(cpu, site, setup->lengths[index], *steps, cap))
            return false;
        registers = timing->make_registers(cpu, site);
        timing->run_boundary(cpu, &registers, site, setup->signature[position], setup->cycles[index],
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        position += setup->lengths[index];
    }
    return false;
}

bool Lufia2RunPartyCommandTileStart(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x81cc93u;
    const bool next_slot = *pc == entry + 3u && cpu->X >= 3u && cpu->X <= 12u && cpu->X % 3u == 0u;
    if ((*pc != entry && !next_slot) || cpu->PB != 0x81u || cpu->DB != 0x97u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    static const uint8_t signature[] = {
        0xa2u, 0u, 0u,
        0xbfu, 0x67u, 0xb5u, 0x97u, 0x85u, 0u,
        0xbfu, 0x68u, 0xb5u, 0x97u, 0x85u, 8u,
        0xbfu, 0x69u, 0xb5u, 0x97u, 0x85u, 9u,
        0xe8u, 0xe8u, 0xe8u, 0xdau,
    };
    static const uint8_t lengths[] = {3u, 4u, 2u, 4u, 2u, 4u, 2u, 1u, 1u, 1u, 1u};
    static const uint8_t cycles[] = {3u, 5u, 3u, 5u, 3u, 5u, 3u, 2u, 2u, 2u, 4u};
    static const PartyTileSetup setup = {
        .entry = 0x81cc93u,
        .first_data = 0x0097b567u,
        .last_data = 0x0097b569u,
        .signature = signature,
        .lengths = lengths,
        .cycles = cycles,
        .signature_size = sizeof signature,
        .count = sizeof lengths / sizeof lengths[0],
    };
    return RunPartyTileSetup(&setup, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, next_slot ? 1u : 0u);
}

static bool RunSelectedPartyCommandTile(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const uint32_t entry = 0x0081ccb5u;
    if (*pc != entry || cpu->PB != 0x81u || cpu->DB != 0x97u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    static const uint8_t signature[] = {
        0xe2u, 0x10u, 0xa5u, 0x47u, 0x29u, 0x0fu, 0xa8u,
        0xbeu, 0x7au, 0xb5u, 0xc2u, 0x10u, 0x86u, 0x26u,
        0xbfu, 0x67u, 0xb5u, 0x97u, 0x38u, 0xe9u, 0x08u, 0x85u, 0u,
        0xbfu, 0x68u, 0xb5u, 0x97u, 0x85u, 8u,
        0xbfu, 0x69u, 0xb5u, 0x97u, 0x85u, 9u,
    };
    static const uint8_t lengths[] = {2u, 2u, 2u, 1u, 3u, 2u, 2u, 4u, 1u, 2u, 2u, 4u, 2u, 4u, 2u};
    static const uint8_t cycles[] = {3u, 3u, 2u, 2u, 4u, 3u, 4u, 5u, 2u, 2u, 3u, 5u, 3u, 5u, 3u};
    static const PartyTileSetup setup = {
        .entry = 0x0081ccb5u,
        .first_data = 0x0097b57au,
        .last_data = 0x0097b668u,
        .signature = signature,
        .lengths = lengths,
        .cycles = cycles,
        .signature_size = sizeof signature,
        .count = sizeof lengths / sizeof lengths[0],
    };
    return RunPartyTileSetup(&setup, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, 0u);
}

static bool RunPartyCommandQueue(const PartyCommandTileHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (host->queue_rows)
        return host->queue_rows(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    return !timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->queue_owned) &&
        host->queue_search(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

static bool ResumeSelectedPartyCommandTile(const PartyCommandTileHost *host, CpuState *cpu,
    uint32_t *pc, long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint32_t selected_tile = 0x0081ccd8u;
    if (*pc != selected_tile || cpu->PB != 0x81u || cpu->DB != 0x97u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    const DirectFieldCallFlow drawn = timing->run_call(cpu, pc, 0x81be58u, 2u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
    if (drawn == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    const uint32_t refresh = 0x0081ccdbu;
    if (drawn != DIRECT_FIELD_CALL_NEXT || *pc != refresh || cpu->PB != 0x81u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    const DirectFieldCallFlow refreshed = timing->run_call(cpu, pc, 0x859dd4u, 3u,
        steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
    if (refreshed == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
        return true;
    if (!host->queue_return)
        return false;
    const uint32_t queue = 0x0085ecdbu;
    if (refreshed == DIRECT_FIELD_CALL_HANDOFF && *pc == queue &&
        RunPartyCommandQueue(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    host->queue_return(cpu, pc, steps, cap, write_epoch, dynamic_epoch);
    const uint32_t first_upload = 0x00859ddau;
    if (host->first_upload && *pc == first_upload && !timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
            host->turn_display_owned)) {
        if (host->first_upload(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
    }
    const uint32_t second_upload = 0x00859decu;
    if (host->second_upload_call && *pc == second_upload && cpu->PB == 0x85u &&
        (cpu->DB == 0x97u || cpu->DB == 0x7eu) &&
        !cpu->m_flag && !cpu->x_flag && !cpu->D && !cpu->_flag_D) {
        const DirectFieldCallFlow queued = timing->run_call(cpu, pc, 0x0085ecdbu, 3u,
            steps, cap, write_epoch, dynamic_epoch, result, host->second_upload_call);
        if (queued == DIRECT_FIELD_CALL_FINISHED)
            return true;
        if (queued == DIRECT_FIELD_CALL_HANDOFF && *pc == queue &&
            RunPartyCommandQueue(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        if (host->resume_second_queue(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
    }
    return timing->finish_wait(cpu, *pc, *steps, cap, result);
}

bool Lufia2RunPartyCommandTileLoop(const PartyCommandTileHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (*pc == 0x81ccd8u && cpu->ram && cpu->S == 0x1fdbu &&
        cpu->ram[cpu->S + 1u] == 0xbfu && cpu->ram[cpu->S + 2u] == 0xcau &&
        !timing->owner_crossed(cpu->S + 2u))
        return ResumeSelectedPartyCommandTile(host, cpu, pc, steps, cap,
            write_epoch, dynamic_epoch, result);
    const uint32_t site = 0x81ccafu;
    for (unsigned draw_slot = 0u; draw_slot < 5u; ++draw_slot) {
        if (*pc != site || cpu->PB != 0x81u || cpu->DB != 0x97u || !cpu->ram ||
            !cpu->m_flag || cpu->x_flag || cpu->S > 0x1ffdu || timing->owner_crossed(cpu->S + 2u))
            return false;
        const unsigned slot = cpu->ram[cpu->S + 1u] | (unsigned)cpu->ram[cpu->S + 2u] << 8;
        if (!slot || slot > 15u || slot % 3u || !timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers = timing->make_registers(cpu, site);
        unsigned offset;
        if (!Lufia2DecompPlainRomOpcode(&registers, site, 0xfau, 1u, &offset))
            return false;
        timing->run_boundary(cpu, &registers, site, 0xfau, 5u, steps, write_epoch, dynamic_epoch,
            Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        const uint32_t compare_slot = site + 1u;
        if (*pc != compare_slot || !timing->boundary_ready(cpu, compare_slot, 3u, *steps, cap))
            return false;
        registers = timing->make_registers(cpu, compare_slot);
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, compare_slot, 0xe0u, 3u, &offset);
        if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 15u) || Lufia2CodeByteDiffers(cart, offset + 2u, 0u))
            return false;
        timing->run_boundary(cpu, &registers, compare_slot, 0xe0u, 3u,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        const uint32_t next_slot = compare_slot + 3u;
        if (*pc != next_slot || !timing->boundary_ready(cpu, next_slot, 2u, *steps, cap))
            return false;
        registers = timing->make_registers(cpu, next_slot);
        cart = Lufia2DecompPlainRomOpcode(&registers, next_slot, 0xd0u, 2u, &offset);
        if (!cart || Lufia2CodeByteDiffers(cart, offset + 1u, 0xe1u))
            return false;
        timing->run_boundary(cpu, &registers, next_slot, 0xd0u, cpu->_flag_Z ? 2u : 3u,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (*pc == 0x0081ccb5u) {
            if (RunSelectedPartyCommandTile(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                return true;
            return ResumeSelectedPartyCommandTile(host, cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result);
        }
        if (*pc != 0x0081cc96u)
            return false;
        if (Lufia2RunPartyCommandTileStart(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        const uint32_t draw = 0x0081ccacu;
        if (*pc != draw || cpu->PB != 0x81u || cpu->DB != 0x97u ||
            !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
            return false;
        const DirectFieldCallFlow drawn = timing->run_call(cpu, pc, 0x81be58u, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunFrameRegisterBoundary);
        if (drawn == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (drawn != DIRECT_FIELD_CALL_NEXT || *pc != site)
            return false;
        if (timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->tile_owned))
            return timing->finish_wait(cpu, *pc, *steps, cap, result);
    }
    return false;
}

#endif

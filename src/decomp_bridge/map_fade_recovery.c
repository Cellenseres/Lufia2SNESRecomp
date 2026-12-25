#include "map_fade_recovery.h"
#include "rom_code_guard.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "direct_continuation_runtime.h"
#include "direct_rom_tail.h"
#include "map_install_continuation.h"
#include "native_rom_control.h"
#include "native_span_bus.h"

bool Lufia2ResumeMapFadeComplete(const MapFadeRecoveryHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if (*pc != 0x838518u || cpu->S != 0x1ffdu)
        return false;

    static const struct {
        uint32_t site, operand;
        uint8_t opcode, length, cycles;
    } setup[] = {
        {0x838518u, 0u, 0x7bu, 1u, 2u},
        {0x838519u, 0x7fd0a1u, 0x8fu, 4u, 5u},
        {0x83851du, 8u, 0xa9u, 2u, 2u},
        {0x83851fu, 0x80953bu, 0x22u, 4u, 8u},
        {0x838523u, 0x83c0efu, 0x20u, 3u, 6u},
        {0x838526u, 0u, 0xa2u, 3u, 3u},
        {0x838529u, 0x20u, 0xa0u, 3u, 3u},
        {0x83852cu, 0x80e722u, 0x22u, 4u, 8u},
        {0x838530u, 0x80cbaeu, 0x22u, 4u, 8u},
        {0x838534u, 0x14u, 0xa9u, 2u, 2u},
        {0x838536u, 0x05b3u, 0x0cu, 3u, 6u},
        {0x838539u, 0xffu, 0xa9u, 2u, 2u},
        {0x83853bu, 0x7fd0fdu, 0x8fu, 4u, 5u},
        {0x83853fu, 0x83b5d3u, 0x22u, 4u, 8u},
        {0x838543u, 0x83a998u, 0x20u, 3u, 6u},
        {0x838546u, 0x83b512u, 0x20u, 3u, 6u},
        {0x838549u, 0x80beafu, 0x22u, 4u, 8u},
        {0x83854du, 0x80be4du, 0x22u, 4u, 8u},
        {0x838551u, 0x83b53bu, 0x22u, 4u, 8u},
        {0x838555u, 0x80be75u, 0x22u, 4u, 8u},
        {0x838559u, 0x1cu, 0xa9u, 2u, 2u},
        {0x83855bu, 0x05b3u, 0x1cu, 3u, 6u},
        {0x83855eu, 0x83a82eu, 0x22u, 4u, 8u},
        {0x838562u, 0x83b52eu, 0x20u, 3u, 6u},
        {0x838565u, 0xa7u, 0x64u, 2u, 3u},
        {0x838567u, 0x83ab4fu, 0x22u, 4u, 8u},
        {0x83856bu, 0x05bdu, 0xadu, 3u, 4u},
        {0x83856eu, 0x06bau, 0x8du, 3u, 4u},
        {0x838571u, 0x05beu, 0xadu, 3u, 4u},
        {0x838574u, 0x06e2u, 0x8du, 3u, 4u},
        {0x838577u, 0x05bfu, 0xadu, 3u, 4u},
        {0x83857au, 0x0692u, 0x8du, 3u, 4u},
        {0x83857du, 0x066au, 0x8du, 3u, 4u},
        {0x838580u, 0x83a746u, 0x22u, 4u, 8u},
        {0x838592u, 0x80f821u, 0x22u, 4u, 8u},
        {0x838596u, 0x8385dcu, 0x22u, 4u, 8u},
    };
    for (unsigned index = 0u; index < sizeof setup / sizeof setup[0]; ++index) {
        const uint32_t site = setup[index].site;
        const uint8_t opcode = setup[index].opcode;
        const unsigned length = setup[index].length;
        if (site == 0x838592u && *pc == 0x838584u &&
            Lufia2ResumeDirectMapTransitionActorFlags(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
            return true;
        /* Paired long calls can leave PB set to the child bank until the next boundary. */
        const uint8_t return_bank = index && setup[index - 1u].opcode == 0x22u
            ? (uint8_t)(setup[index - 1u].operand >> 16) : 0x83u;
        if (*pc != site || cpu->S != 0x1ffdu || cpu->DB != 0x83u ||
            !cpu->ram || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
            (cpu->PB != 0x83u && cpu->PB != return_bank) ||
            !timing->boundary_ready(cpu, site, length, *steps, cap))
            return false;
        if (opcode == 0x20u || opcode == 0x22u) {
            const DirectFieldCallFlow child = timing->run_call(cpu, pc, setup[index].operand,
                length - 1u, steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunNativeRomControl);
            if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (host->resume_probe && site == 0x838523u && child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x83c0efu) {
                host->resume_probe(cpu, pc, steps, write_epoch, dynamic_epoch);
                if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                    return true;
                if (*pc == 0x838526u)
                    continue;
            }
            if (site == 0x838530u && child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x80cbaeu &&
                cpu->PB == 0x80u && cpu->S == 0x1ffau &&
                Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == 0x838533u) {
                if (host->resume_event_timer(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
                if (*pc == 0x838534u)
                    continue;
            }
            if (site == 0x83853fu && child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x80cbaeu) {
                if (ResumeDirectMapHeaderTimer(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                        host->resume_event_timer))
                    return true;
                if (*pc == 0x838543u)
                    continue;
            }
            if (site == 0x838549u && child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x809db0u) {
                if (ResumeDirectMapTextReturn(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
                if (*pc == 0x83854du)
                    continue;
            }
            if (site == 0x83854du && child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x809db0u) {
                if (ResumeDirectMapInitialSceneRecord(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
                if (*pc == 0x838551u)
                    continue;
            }
            if (site == 0x838551u && child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x80cbaeu) {
                if (ResumeDirectMapInstallTimer(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                        host->resume_event_timer))
                    return true;
                if (*pc == 0x838555u)
                    continue;
            }
            if (site == 0x83855eu && child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x83ab4fu &&
                cpu->S == 0x1ff6u &&
                Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 5u) == 0x838561u) {
                const bool returned = host->resume_record(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, 0x1ff9u, 0x83a852u);
                if (host->resume_rebuild) {
                    if (returned && host->resume_rebuild(cpu, pc, steps, cap,
                            write_epoch, dynamic_epoch, result, host->resume_record))
                        return true;
                    if (*pc == 0x838562u)
                        continue;
                }
                return timing->finish_wait(cpu, *pc, *steps, cap, result);
            }
            if (site == 0x838567u && child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x83ab4fu &&
                cpu->S == 0x1ffau &&
                Lufia2DecompStackLongReturn(cpu->ram + cpu->S + 1u) == 0x83856au) {
                const bool returned = host->resume_record(cpu, pc, steps, cap,
                    write_epoch, dynamic_epoch, 0x1ffdu, 0x83856bu);
                if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                    return true;
                if (returned)
                    continue;
            }
            if (host->resume_fine_position && site == 0x838580u && child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x83a746u) {
                if (host->resume_fine_position(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
                if (*pc == 0x838584u)
                    continue;
                return false;
            }
            if (site == 0x838596u && child == DIRECT_FIELD_CALL_HANDOFF && *pc == 0x80cbaeu &&
                cpu->S == 0x1ff0u) {
                if (ResumeDirectMapHeaderTimer(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
                        host->resume_event_timer))
                    return true;
                return Lufia2ResumeDirectMapReloadClears(cpu, pc, steps, cap, write_epoch, dynamic_epoch,
                    result, host->resume_decompression);
            }
            if (child != DIRECT_FIELD_CALL_NEXT)
                return false;
            continue;
        }
        Interp816 registers = timing->make_registers(cpu, site);
        unsigned offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, opcode, length, &offset);
        if (!cart)
            return false;
        for (unsigned byte = 1u; byte < length; ++byte)
            if (Lufia2CodeByteDiffers(cart, offset + byte, (uint8_t)(setup[index].operand >> (8u * (byte - 1u)))))
                return false;
        timing->run_boundary(cpu, &registers, site, opcode, setup[index].cycles,
            steps, write_epoch, dynamic_epoch, Lufia2DecompRunNativeRomControl);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

bool Lufia2ResumeMapLateFadeReturn(const MapFadeRecoveryHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (*pc != 0x8385d6u || cpu->PB != 0x83u || cpu->DB != 0x83u || cpu->S != 0x1ffdu ||
        !cpu->ram || !cpu->m_flag || !cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[0x1ffeu] != 0x33u || cpu->ram[0x1fffu] != 0x80u)
        return false;
    static const DirectRomStep tail[] = {
        {0x8385d6u, 1u, 0xa9u, 2u, 2u},
        {0x8385d8u, 0x0622u, 0x1cu, 3u, 6u},
        {0x8385dbu, 0u, 0x60u, 1u, 6u},
        {0x838034u, 0xceu, 0x80u, 2u, 3u},
    };
    if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            tail, sizeof tail / sizeof tail[0]))
        return true;
    if (host->resume_wait && *pc == 0x838004u && cpu->S == 0x1fffu)
        return host->resume_wait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
    return false;
}
#endif

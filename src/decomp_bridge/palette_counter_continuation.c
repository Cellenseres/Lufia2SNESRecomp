#include "palette_counter_continuation.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "field_memory_spans.h"
#include "menu_control_spans.h"
#include "menu_raster_spans.h"
#include "menu_text_position_spans.h"
#include "native_continuation.h"
#include "native_rom_control.h"
#include "native_span_clock.h"
#include "render_timing_spans.h"
#include "render_transfer_spans.h"
#include "sprite_loading_spans.h"

bool Lufia2PaletteGridCaller(const CpuState *cpu) {
    return cpu->S >= 0x1ff2u && cpu->S <= 0x1ff4u &&
        cpu->ram[0x1ff5u] == 0xa3u && cpu->ram[0x1ff6u] == 0x80u &&
        cpu->ram[0x1ff7u] == 0x8eu && cpu->ram[0x1ff8u] == 0x9au &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) == 0x8eb014u;
}

static bool EquipmentPaletteWaitCaller(const CpuState *cpu) {
    return cpu->S >= 0x1fe6u && cpu->S <= 0x1fe8u &&
        cpu->ram[0x1fe9u] == 0x67u && cpu->ram[0x1feau] == 0x80u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1febu) == 0x868ff4u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1feeu) == 0x829af9u &&
        cpu->ram[0x1ff1u] == 0x4fu && cpu->ram[0x1ff2u] == 0xb8u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) == 0x8eb014u;
}

bool Lufia2PaletteRedrawWaitCaller(const CpuState *cpu) {
    return cpu->S >= 0x1feau && cpu->S <= 0x1fecu &&
        cpu->ram[0x1fedu] == 0x67u && cpu->ram[0x1feeu] == 0x80u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1fefu) == 0x868ff4u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff2u) == 0x829af9u &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) == 0x8eb014u;
}

static bool IsPaletteRedrawSite(uint32_t site) {
    return (site >= 0x8289a4u && site <= 0x8289bbu) ||
        (site >= 0x868cdau && site <= 0x868cf4u) ||
        (site >= 0x868e79u && site <= 0x868eafu) ||
        (site >= 0x82a432u && site <= 0x82a43eu) ||
        (site >= 0x8ee751u && site <= 0x8ee7bfu) ||
        (site >= 0x8293cfu && site <= 0x8293f5u) ||
        (site >= 0x829a8fu && site <= 0x829a96u) ||
        (site >= 0x829ae0u && site <= 0x829af6u);
}

int Lufia2RunPaletteCounterSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned room, long *steps) {
    long tail_steps;
    int cycles = 0;
    switch (site) {
    case 0x86057du: case 0x860580u:
        return Lufia2DecompRunRamTransferSpan(registers, cpu, site, opcode, dynamic_epoch,
            write_epoch, room, steps);
    case 0x8690ccu: case 0x8690f2u: case 0x869105u: case 0x869150u:
        cycles = Lufia2DecompRunForwardBlockMove(registers, cpu, site, opcode, dynamic_epoch,
            write_epoch, room, &tail_steps);
        break;
    case 0x86911fu: case 0x869121u: case 0x869130u:
        if (room >= (site == 0x86911fu ? 7u : site == 0x869121u ? 6u : 17u))
            cycles = Lufia2DecompRunMenuSlotPaletteSetup(registers, cpu, site, opcode,
                dynamic_epoch, write_epoch, &tail_steps);
        break;
    case 0x869153u: case 0x869162u:
        if (room >= (site == 0x869153u ? 8u : 2u))
            cycles = Lufia2DecompRunMenuSlotPaletteAdvance(registers, cpu, site, opcode,
                dynamic_epoch, write_epoch, &tail_steps);
        break;
    case 0x8280a5u:
        if (room >= 5u)
            cycles = Lufia2DecompRunMenuTileBlockStart(registers, cpu, site, opcode,
                dynamic_epoch, write_epoch, &tail_steps);
        break;
    case 0x8280b0u: case 0x8280bdu: case 0x8280c9u:
        if (room >= (site == 0x8280bdu ? 8u : site == 0x8280b0u ? 2u : 1u))
            cycles = Lufia2DecompRunMenuTileBlockRow(registers, cpu, site, opcode,
                dynamic_epoch, write_epoch, &tail_steps);
        break;
    case 0x8280b3u:
        if (room >= 6u)
            cycles = Lufia2DecompRunMenuTileBlock(registers, cpu, site, opcode,
                dynamic_epoch, write_epoch);
        if (cycles)
            *steps = 5;
        return cycles;
    default:
        if (site >= 0x828069u && site <= 0x8280a4u)
            return Lufia2DecompRunBank82Span(registers, cpu, site, opcode, dynamic_epoch,
                write_epoch, room, steps);
        if (site >= 0x868ff6u && site <= 0x869021u)
            return Lufia2DecompRunMenuImageCopyFrame(registers, cpu, site, opcode, dynamic_epoch,
                write_epoch, room, steps);
        if (site >= 0x868cdau && site <= 0x868cf4u)
            return Lufia2DecompRunSpriteSetTableSpan(registers, cpu, site, opcode, dynamic_epoch,
                write_epoch, room, steps);
        if ((site >= 0x868f6fu && site <= 0x868ff5u) || (site >= 0x828044u && site <= 0x828068u) ||
            IsPaletteRedrawSite(site))
            return Lufia2RunNativeContinuation(registers, cpu, site, dynamic_epoch,
                write_epoch, true, room, steps);
        break;
    }
    if (cycles)
        *steps = Lufia2SpanStepsSinceProgress(*steps, tail_steps);
    return cycles;
}

bool Lufia2RunPaletteCounterChild(const PaletteCounterHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = host->timing;
    while (!timing->finish_wait(cpu, *pc, *steps, cap, result)) {
        const uint32_t site = *pc;
        const bool palette = (site >= 0x8690c0u && site <= 0x8690d2u) ||
            (site >= 0x8690e6u && site <= 0x86910bu) ||
            (site >= 0x86911fu && site <= 0x869162u);
        const bool grid = site >= 0x828069u && site <= 0x8280c9u;
        const bool grid_wait = site >= 0x8293c2u && site <= 0x8293ceu;
        const bool medium_setup = (site >= 0x868f45u && site <= 0x868f53u) ||
            (site >= 0x808e9du && site < 0x808eefu);
        if (site >= 0x808eefu && site <= 0x808f92u) {
            if (host->resume_decompression(cpu, pc, steps, write_epoch, dynamic_epoch, result))
                return true;
            if (*pc != 0x868f57u && *pc != 0x868f2du)
                return false;
            continue;
        }
        const bool staged_upload = (site >= 0x868ed9u && site <= 0x868ef0u) ||
            (site >= 0x868f1bu && site <= 0x868f44u) ||
            (site >= 0x868f57u && site <= 0x868f6eu);
        const bool images = staged_upload || (site >= 0x868f6fu && site <= 0x869021u) ||
            (site >= 0x828044u && site <= 0x828068u) || site == 0x86057du || site == 0x860580u;
        if (grid_wait) {
            if (cpu->PB != 0x82u || cpu->DB != 0x83u || !cpu->ram)
                return false;
            const bool image_caller = cpu->S >= 0x1feeu && cpu->S <= 0x1ff0u &&
                cpu->ram[0x1ff1u] == 0x67u && cpu->ram[0x1ff2u] == 0x80u &&
                Lufia2PaletteCounterCaller(cpu);
            if (!Lufia2PaletteGridCaller(cpu) && !image_caller &&
                !Lufia2PaletteRedrawWaitCaller(cpu) && !EquipmentPaletteWaitCaller(cpu))
                return false;
            if (host->save_wait_hook && site <= 0x8293c4u && timing->run_hook(cpu, pc, steps, write_epoch,
                    dynamic_epoch, host->save_wait_hook))
                continue;
            if (site == 0x8293c6u || site == 0x8293c8u || site == 0x8293cau) {
                if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->world_wait_hook))
                    return false;
                continue;
            }
            if (site >= 0x8293ccu) {
                if (host->frame_return(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
                if (*pc == 0x8280a4u && cpu->S == 0x1ff6u)
                    continue;
                return false;
            }
        }
        const bool redraw = IsPaletteRedrawSite(site);
        if ((!palette && !grid && !grid_wait && !images && !medium_setup && !redraw) ||
            !timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0x40u || opcode == 0xfcu ||
            (opcode == 0x22u && site != 0x868eecu && site != 0x868ff1u && site != 0x868f29u && site != 0x868f40u &&
                site != 0x868f53u && site != 0x868f6au && site != 0x8289b0u &&
                site != 0x829a92u && site != 0x82a43au && site != 0x8293d6u && site != 0x829af6u) ||
            (opcode == 0x20u && site != 0x828080u && site != 0x8280a1u && site != 0x828065u &&
                site != 0x868fa2u && site != 0x868fb5u && site != 0x868fc8u && site != 0x869009u &&
                site != 0x829a8fu && site != 0x829a96u && site != 0x82a43eu && site != 0x829ae9u) ||
            (opcode == 0x60u && (cpu->S > 0x1ffdu || timing->owner_crossed(cpu->S + 2u))) ||
            (opcode == 0x6bu && (cpu->S > 0x1ffcu || timing->owner_crossed(cpu->S + 3u))))
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, Lufia2RunPaletteCounterSpan);
    }
    return true;
}

bool Lufia2PaletteCounterCaller(const CpuState *cpu) {
    if (!cpu->ram)
        return false;
    const uint32_t palette_caller = Lufia2DecompStackLongReturn(cpu->ram + 0x1ff3u);
    const uint32_t menu_caller = Lufia2DecompStackLongReturn(cpu->ram + 0x1ff6u);
    if (Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) != 0x8eb014u)
        return false;
    return ((palette_caller == 0x868ec6u || palette_caller == 0x868eefu) && menu_caller == 0x829a65u) ||
           (palette_caller == 0x868f43u && menu_caller == 0x829a69u) ||
           (palette_caller == 0x868f6du && menu_caller == 0x829a6du) ||
           (palette_caller == 0x868ff4u && menu_caller == 0x829a71u);
}

bool Lufia2ResumePaletteCounterCaller(const PaletteCounterHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = host->timing;
    if (!cpu->ram || cpu->DB != 0x83u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    if (*pc == 0x828068u) {
        if (cpu->PB != 0x82u || cpu->S != 0x1ff2u || !Lufia2PaletteCounterCaller(cpu))
            return false;
    } else if (*pc != 0x829a66u || cpu->PB != 0x82u || cpu->S != 0x1ff8u ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) != 0x8eb014u) {
        return false;
    }
    for (;;) {
        const uint32_t site = *pc;
        uint32_t target = 0u;
        uint8_t call_frame = 3u;
        switch (site) {
        case 0x829a66u: target = 0x868f1bu; break;
        case 0x829a6au: target = 0x868f45u; break;
        case 0x829a6eu: target = 0x868f6fu; break;
        case 0x829a72u: target = 0x8690c0u; break;
        case 0x829a76u: target = 0x8690e6u; break;
        case 0x829a7au: target = 0x8690f9u; break;
        case 0x829a7eu: target = 0x86911fu; break;
        case 0x829a8cu: target = 0x828069u; call_frame = 2u; break;
        case 0x829a8fu: target = 0x8289a4u; call_frame = 2u; break;
        default: break;
        }
        if (target) {
            const DirectFieldCallFlow child = timing->run_call(cpu, pc, target, call_frame,
                steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
            if (child == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (child == DIRECT_FIELD_CALL_HANDOFF && site >= 0x829a66u && site <= 0x829a8cu) {
                if (Lufia2RunPaletteCounterChild(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
                    return true;
                if (*pc == site + call_frame + 1u && cpu->S == 0x1ff8u)
                    continue;
            }
            if (child != DIRECT_FIELD_CALL_NEXT)
                return false;
            cpu->PB = 0x82u;
            continue;
        }
        const bool returning = site == 0x828068u || site == 0x868f44u ||
            site == 0x868f6eu || site == 0x868ff5u;
        const bool row_setup = site >= 0x829a82u && site < 0x829a8cu;
        if ((!returning && !row_setup) ||
            (returning && (cpu->S > 0x1ffcu || timing->owner_crossed(cpu->S + 3u))) ||
            !timing->boundary_ready(cpu, site, 1u, *steps, cap))
            return false;
        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            (returning && opcode != 0x6bu) ||
            (row_setup && opcode != 0xa9u && opcode != 0xa2u &&
             opcode != 0x85u && opcode != 0x86u && opcode != 0x8eu))
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap, write_epoch, dynamic_epoch, NULL);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
}

bool Lufia2ResumePaletteUpload(const PaletteCounterHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    if (!cpu->ram || cpu->S != 0x1ff5u || cpu->PB != 0x86u || cpu->DB != 0x83u ||
        !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) != 0x8eb014u)
        return false;
    const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + 0x1ff6u);
    const bool primary_upload = *pc == 0x868ed9u && caller == 0x829a65u;
    if (!primary_upload && (*pc != 0x868f2du || caller != 0x829a69u) &&
        (*pc != 0x868f57u || caller != 0x829a6du))
        return false;
    if (Lufia2RunPaletteCounterChild(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    return primary_upload && *pc == 0x829a66u &&
        Lufia2ResumePaletteCounterCaller(host, cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}
#endif

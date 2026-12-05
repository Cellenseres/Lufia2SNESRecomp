#include "map_reload_decompression.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "field_memory_spans.h"
#include "native_rom_control.h"

static uint16_t MapDecompressEpilogueStack(uint32_t pc, uint16_t stack) {
    /* Reference copies save an index above the decompression frame. */
    if ((pc >= 0x808f5fu && pc <= 0x808f6au) ||
        (pc >= 0x808f72u && pc <= 0x808f90u) ||
        (pc >= 0x808f39u && pc <= 0x808f3eu))
        return stack + 2u;
    if (pc == 0x808f22u || pc == 0x808f23u)
        return stack - (pc - 0x808f21u);
    return stack;
}

bool Lufia2ResumeMapReloadDecompression(const MapReloadDecompressionHost *host, CpuState *cpu,
    uint32_t *pc, long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const bool restoring = *pc >= 0x808f21u && *pc <= 0x808f23u;
    if (cpu->PB != 0x80u || cpu->D || cpu->_flag_D ||
        (!restoring && (cpu->DB != 0x7eu || cpu->x_flag)) ||
        !cpu->ram || cpu->S < 0x1f03u || cpu->S > 0x1ff8u ||
        !host->ready())
        return false;

    const bool reload = Lufia2DecompStackLongReturn(cpu->ram + 0x1fecu) == 0x80f05bu &&
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ffbu) == 0x838599u;
    const uint16_t epilogue_stack = reload ? 0x1fe9u : MapDecompressEpilogueStack(*pc, cpu->S);
    if (!reload) {
        if (epilogue_stack > 0x1ffau)
            return false;
        const uint32_t caller = Lufia2DecompStackLongReturn(cpu->ram + epilogue_stack + 3u);
        const bool scene_palette = caller == 0x80f24eu;
        const uint32_t menu_caller = Lufia2DecompStackLongReturn(cpu->ram + 0x1ff6u);
        const bool menu_palette = epilogue_stack == 0x1ff0u &&
            ((caller == 0x868ed8u && menu_caller == 0x829a65u) ||
             (caller == 0x868f2cu && menu_caller == 0x829a69u) ||
             (caller == 0x868f56u && menu_caller == 0x829a6du)) &&
            Lufia2DecompStackLongReturn(cpu->ram + 0x1ff9u) == 0x8eb014u;
        if (caller != 0x80f05bu && caller != 0x8195e9u && caller != 0x819627u &&
            caller != 0x81ba0bu && caller != 0x81ba26u &&
            !scene_palette && !menu_palette)
            return false;
    }

    const long cap = timing->step_cap();
    while (*pc >= 0x808eefu && *pc <= 0x808f92u) {
        const uint32_t site = *pc;
        if (timing->finish_wait(cpu, site, *steps, cap, result))
            return true;
        if (!timing->boundary_ready(cpu, site, 1u, *steps, cap) ||
            (site >= 0x808f21u && site <= 0x808f23u && cpu->S != epilogue_stack + (site - 0x808f21u)))
            return false;
        if (timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch,
                host->owns_hook))
            continue;

        Interp816 registers;
        uint8_t opcode;
        if (!timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            opcode == 0x20u || opcode == 0x22u || opcode == 0xfcu ||
            opcode == 0x60u || opcode == 0x40u ||
            (opcode == 0x6bu && (site != 0x808f23u || (!reload && timing->owner_crossed(cpu->S + 3u)))))
            return false;

        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, Lufia2DecompRunDecompressSpan);
    }
    return timing->finish_wait(cpu, *pc, *steps, cap, result);
}
#endif

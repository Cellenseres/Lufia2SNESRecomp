#include "nmi_child_call.h"

#include <assert.h>
#include <stdlib.h>

#include "direct_nmi_runtime.h"
#include "frame_paired_calls.h"
#include "frame_returns.h"
#include "native_rom_control.h"
#include "native_span_bus.h"

int Lufia2BridgeRunDirectNmiCall(CpuState *cpu, uint32_t *pc, long *steps, uint32_t target) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || SNESRECOMP_REVERSE_DEBUG
    (void)cpu;
    (void)pc;
    (void)steps;
    (void)target;
    return 0;
#else
    const uint32_t site = *pc;
    const bool far = site == 0x800067u || site == 0x80006cu;
    const uint8_t frame_size = far ? 3u : 2u;
    const uint32_t return_pc = site + frame_size + 1u;
    static int traced = -1;
    if (traced < 0)
        traced = getenv("SNESRECOMP_IBRWATCH") || getenv("SNESRECOMP_CYC_WATCH") ||
            getenv("SNESRECOMP_INTERP_DTRACE") || getenv("SNESRECOMP_WLOG_STATE");
    if (traced || !lufia2_nmi_child_call_host.scheduler_clear() ||
        cpu->PB != 0x80u || cpu->S < 0x1f02u || cpu->S >= 0x1ffcu ||
        !g_snes->inNmi || g_snes->inIrq ||
        !Lufia2DecompFrameRangeQuiet(site, return_pc) || *steps >= lufia2_direct_nmi_runtime.step_cap())
        return 0;
    const bool compiled = cpu_dispatch_has_entry(cpu, target);
    const bool tracked = FramePairedCallTracks(target);
    if (far && (!compiled || tracked))
        return 0;
    if (compiled ? ((!far && !tracked) || lufia2_nmi_child_call_host.target_excluded(target) ||
                    FramePairedCallBlocked(target, true, false, false, lufia2_direct_nmi_runtime.step_cap() - *steps) ||
                    cpu_dispatch_inline_arg_bytes(target))
                 : (target != 0x800067u && target != 0x80006cu))
        return 0;

    Interp816 registers = lufia2_direct_nmi_runtime.make_registers(cpu, site, true);
    if (compiled && Lufia2DecompNeedsTimedCall(site, target, &registers))
        return 0;
    if (!far) {
        unsigned rom_offset;
        const Cart *cart = Lufia2DecompPlainRomOpcode(&registers, site, 0x20u, 3u, &rom_offset);
        if (!cart || cart->rom[rom_offset + 1u] != (uint8_t)target ||
            cart->rom[rom_offset + 2u] != (uint8_t)(target >> 8))
            return 0;
    }

    if (lufia2_nmi_child_call_host.use_child_boundaries && site >= 0x8087ccu && site <= 0x808826u) {
        if (!registers.mf || registers.xf)
            return 0;
        const uint8_t opcode = lufia2_direct_nmi_runtime.begin_opcode(cpu, site);
        const unsigned cycles = Lufia2DecompRunDirectCall(&registers, site, opcode, target, false);
        assert(cycles == 6u);
        lufia2_direct_nmi_runtime.finish_opcode(cpu, &registers, cycles);
    } else {
        lufia2_direct_nmi_runtime.run_stack_opcode(cpu, &registers, site);
    }
    assert(((uint32_t)registers.k << 16 | registers.pc) == target);
    if (!compiled) {
        lufia2_nmi_child_call_host.record_gap(cpu, site, target);
        *pc = target;
        ++*steps;
        return 0;
    }

    return lufia2_nmi_child_call_host.dispatch_child(cpu, pc, steps,
        target, return_pc, frame_size, tracked);
#endif
}

#include "nmi_circle_window.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "direct_nmi_runtime.h"
#include "frame_paired_calls.h"
#include "frame_return_host.h"
#include "frame_returns.h"
#include "native_continuation.h"
#include "native_rom_control.h"
#include "native_span_clock.h"
#include "nmi_child_call.h"
#include "nmi_runtime_entry.h"
#include "owner_runner_host.h"

static Interp816 DirectNmiCircleRegisters(CpuState *cpu, uint32_t pc) {
    Interp816 registers = lufia2_direct_nmi_runtime.make_registers(cpu, pc, true);
    registers.read_word = lufia2_nmi_entry_host.read_word;
    registers.write_word = lufia2_nmi_entry_host.write_word;
    return registers;
}

int Lufia2RunDirectNmiCircleWindow(CpuState *cpu, uint32_t *pc, long *steps) {
    const uint32_t entry = 0x85b208u;
    const uint32_t last = 0x85b2a0u;
    const uint16_t stack = cpu->S;
    if (*pc != entry || !DirectNmiStackReady(cpu) || cpu->PB != 0x85u || cpu->DB != 0x85u ||
        cpu->D || cpu->_flag_D || !cpu->m_flag || cpu->x_flag ||
        stack < 0x1f08u || stack > 0x1ffbu || cpu->ram[stack + 1u] != 0x3bu ||
        cpu->ram[stack + 2u] != 0x8fu || cpu->ram[stack + 3u] != 0x78u ||
        cpu->ram[stack + 4u] != 0x8eu || !Lufia2DecompFrameRangeQuiet(entry, last + 1u))
        return 0;

    const NmiEntryHost *host = &lufia2_nmi_entry_host;
    const DirectNmiRuntime *runtime = &lufia2_direct_nmi_runtime;
    const long cap = runtime->step_cap();
    Interp816 registers = DirectNmiCircleRegisters(cpu, entry);
    while (*pc >= entry && *pc <= last && *steps < cap) {
        const uint32_t site = *pc;
        uint8_t opcode;
        if (registers.waiting || registers.stopped || registers.nmiWanted || registers.irqWanted ||
            !Lufia2FindNativeOpcode(cpu, site, &opcode))
            break;
        const bool widths_call = site == 0x85b220u && opcode == 0x20u &&
            cpu_dispatch_has_entry(cpu, 0x85b26du) &&
            !Lufia2DecompNeedsTimedCall(site, 0x85b26du, &registers);
        runtime->begin_opcode(cpu, site);
        int cycles = 0;
        if (Lufia2DecompIsNmiRomOpcode(opcode) || opcode == 0xf4u)
            cycles = Lufia2RunNativeContinuation(&registers, cpu, site,
                *lufia2_frame_return_host.dynamic_progress_epoch, *lufia2_native_span_timing.write_epoch,
                false, (unsigned)(cap - *steps), steps);
        if (cycles) {
            *host->bus_timing_active = 0;
            lufia2_owner_runner_host.write_registers(&registers, cpu);
        } else {
            cycles = Lufia2RunRecompiledInstruction(&registers, opcode);
            runtime->finish_opcode(cpu, &registers, (unsigned)cycles);
        }
        *pc = (uint32_t)registers.k << 16 | registers.pc;
        if (widths_call && *pc == 0x85b26du) {
            const int finished = lufia2_nmi_child_call_host.dispatch_child(cpu, pc, steps, *pc, 0x85b223u,
                2u, FramePairedCallTracks(*pc));
            if (finished || *pc != 0x85b223u)
                return finished;
            registers = DirectNmiCircleRegisters(cpu, *pc);
        } else {
            ++*steps;
        }
    }
    return 0;
}
#endif

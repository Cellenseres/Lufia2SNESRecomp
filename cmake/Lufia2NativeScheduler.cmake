include_guard(GLOBAL)

include("${CMAKE_CURRENT_LIST_DIR}/Lufia2NativePatches.cmake")

function(lufia2_compose_native_scheduler text_var)
    set(_text "${${text_var}}")
    set(_boundary [=[#include "decomp_bridge/boundary_opcode.h"

#include "decomp_bridge/native_scheduler.h"

typedef struct BoundaryCpuPolicy {
    int (*read_opcode)(void *memory, uint32_t pc);
    int (*step)(Interp816 *registers);
} BoundaryCpuPolicy;

#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || \
    (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
#define LUFIA2_HAVE_REFERENCE_BOUNDARY_CPU 1
static int ReadReferenceBoundaryOpcode(void *memory, uint32_t pc) {
    return bridge_bus_read(memory, pc);
}

static const BoundaryCpuPolicy kReferenceBoundaryCpu = {ReadReferenceBoundaryOpcode, interp816_runOpcode};
#endif

static int ReadCompiledBoundaryOpcode(void *memory, uint32_t pc) {
    uint8_t opcode;
    const bool compiled = Lufia2FindNativeOpcode(memory, pc, &opcode);
    /* Preserve the physical fetch for timing and open-bus state. */
    (void)bridge_bus_read(memory, pc);
    return compiled ? opcode : -1;
}


static const BoundaryCpuPolicy kCompiledBoundaryCpu = {ReadCompiledBoundaryOpcode, Lufia2StepCompiledBoundary};

static int MissingNativeInstruction(CpuState *cpu, Interp816 *registers) {
    extern bool g_fail;
    if (!g_fail)
        fprintf(stderr, "[lufia2] missing native CPU instruction at $%02X:%04X (M=%u, X=%u)\n",
                (unsigned)registers->k, (unsigned)registers->pc,
                (unsigned)registers->mf, (unsigned)registers->xf);
    g_fail = true;
    s_interp_bus_timing_active = 0;
    sync_interp_to_cpu(registers, cpu);
    bridge_apu_flush(cpu);
    return 0;
}

static int RunGuestBoundary(const BoundaryCpuPolicy *policy, CpuState *cpu, uint32_t entry_pc24,]=])
    _lufia2_replace_native_seam(_text
        "static int _interp_run_core(CpuState *cpu, uint32_t entry_pc24,"
        "${_boundary}")

    set(_fetch [=[        uint8_t compiled_opcode;
        const bool has_compiled_opcode = Lufia2FindNativeOpcode(cpu, pc_before, &compiled_opcode);
        /* Keep the fetch on the bus for timing and open-bus state. */
        const uint8_t fetched_opcode = bridge_bus_read(cpu, pc_before);
        const uint8_t op = has_compiled_opcode ? compiled_opcode : fetched_opcode;]=])
    _lufia2_replace_native_seam(_text "${_fetch}"
        [=[        const int instruction = policy->read_opcode(cpu, pc_before);
        if (instruction < 0 && !BoundarySkipsInstruction(&in))
            return MissingNativeInstruction(cpu, &in);
        const uint8_t op = instruction < 0 ? 0xeau : (uint8_t)instruction;]=])
    set(_step [=[        if (!_cyc) {
            const uint32_t instruction_pc = (uint32_t)in.k << 16 | in.pc;
            uint8_t instruction;
            _cyc = Lufia2FindNativeOpcode(cpu, instruction_pc, &instruction)
                ? Lufia2RunCompiledInstruction(&in, instruction) : interp816_runOpcode(&in);
        }]=])
    _lufia2_replace_native_seam(_text "${_step}"
        [=[        if (!_cyc) {
            _cyc = policy->step(&in);
            if (_cyc < 0)
                return MissingNativeInstruction(cpu, &in);
        }]=])

    set(_arguments [=[CpuState *cpu, uint32_t entry_pc24,
                                 uint16_t s_exit, uint32_t *out_landing,
                                 uint32_t *out_return_pc,
                                 uint32_t yield_pc, uint16_t yield_flag_addr,
                                 uint8_t yield_flag_value,
                                 int reset_cap_on_bounce,
                                 const uint32_t *stop_pcs, int n_stop,
                                 int stop_on_rti]=])
    _lufia2_replace_native_seam(_text "static int interp_bridge_run_ex2(${_arguments}) {"
        "static int RunGuestBoundaryWithPolicy(const BoundaryCpuPolicy *policy, ${_arguments}) {")
    _lufia2_replace_native_seam(_text
        "_r = _interp_run_core(cpu, entry_pc24, start_pc, entry_steps,"
        "_r = RunGuestBoundary(policy, cpu, entry_pc24, start_pc, entry_steps,")

    set(_entries [=[
    const BoundaryCpuPolicy *policy = &kCompiledBoundaryCpu;
#if defined(LUFIA2_HAVE_REFERENCE_BOUNDARY_CPU)
    if (cpu != &g_cpu)
        policy = &kReferenceBoundaryCpu;
#endif
    return RunGuestBoundaryWithPolicy(policy, cpu, entry_pc24, s_exit, out_landing,
        out_return_pc, yield_pc, yield_flag_addr, yield_flag_value, reset_cap_on_bounce,
        stop_pcs, n_stop, stop_on_rti);
}

int Lufia2RunNativeFrameBoundary(CpuState *cpu, uint32_t pc) {
    return RunGuestBoundaryWithPolicy(&kCompiledBoundaryCpu, cpu, pc, cpu->S,
        NULL, NULL, 0xFFFFFFFEu, 0, 0, 0, NULL, 0, 0);
}

int Lufia2RunNativeInterruptBoundary(CpuState *cpu, uint32_t pc) {
    ppudma_note_interrupt(g_snes && g_snes->inNmi);
    return RunGuestBoundaryWithPolicy(&kCompiledBoundaryCpu, cpu, pc, cpu->S,
        NULL, NULL, 0, 0, 0, 0, NULL, 0, 1);
}

]=])
    set(_entry_marker "/* Public entry: exit watermark = the current stack depth")
    _lufia2_replace_native_seam(_text "${_entry_marker}"
        "static int interp_bridge_run_ex2(${_arguments}) {\n${_entries}${_entry_marker}")
    set(${text_var} "${_text}" PARENT_SCOPE)
endfunction()

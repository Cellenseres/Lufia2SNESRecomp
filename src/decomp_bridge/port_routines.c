#include "port_routines.h"

#include "native_program.h"
#include "snes/interp_bridge.h"

#if defined(LUFIA2_EXACT_TIMING) && !defined(LUFIA2_HAVE_CPU_REFERENCE)
static void EnterPortRoutine(CpuState *cpu, uint32_t pc) {
    (void)cpu;
    const NativeProgram *program = lufia2_native_program;
    for (size_t i = 0; i < program->port_routine_count; ++i)
        if (program->port_routines[i].site == (pc | 0x800000u))
            interp_bridge_pre_opcode_redirect(program->port_routines[i].target);
}

void Lufia2PortRoutinesInstall(void) {
    const NativeProgram *program = lufia2_native_program;
    for (size_t i = 0; i < program->port_routine_count; ++i)
        interp_bridge_set_pre_opcode_hook(program->port_routines[i].site, EnterPortRoutine);
}
#endif

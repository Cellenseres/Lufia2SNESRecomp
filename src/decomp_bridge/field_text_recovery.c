#include "field_text_recovery.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "native_rom_control.h"
#include "native_span_bus.h"

static bool IsRecoveryFrameWait(uint32_t pc) {
    return pc == 0x80bf0bu || pc == 0x80bf0du || pc == 0x80bf0fu;
}

bool Lufia2ResumeFieldTextRecovery(const FieldTextRecoveryHost *host, CpuState *cpu, uint32_t *pc, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    if ((*pc != 0x80bf0du && *pc != 0x80bf0fu) || !cpu->ram ||
        cpu->PB != 0x80u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->S != 0x1ff6u || cpu->ram[0x1ff7u] != 0xfeu || cpu->ram[0x1ff8u] != 0xa2u ||
        host->observers_active())
        return false;

    const long cap = timing->step_cap();
    const uint32_t exit = 0x80bf11u;
    for (;;) {
        while (IsRecoveryFrameWait(*pc)) {
            if (timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, host->owns_recovery_wait))
                return false;
        }
        if (*pc != exit || cpu->S != 0x1ff6u ||
            !timing->boundary_ready(cpu, exit, 1u, *steps, cap))
            return timing->finish_wait(cpu, *pc, *steps, cap, result);
        Interp816 registers = timing->make_registers(cpu, exit);
        unsigned offset;
        if (!Lufia2DecompPlainRomOpcode(&registers, exit, 0x60u, 1u, &offset))
            return false;
        timing->run_boundary(cpu, &registers, exit, 0x60u, 6u,
            steps, write_epoch, dynamic_epoch, host->run_wait_boundary);
        *pc = ((uint32_t)registers.k << 16) | registers.pc;
        ++*steps;
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (*pc != 0x80a2ffu)
            return false;
        if (host->run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x80a2ffu, 0x80a302u))
            return true;
        if (*pc == 0x80a302u)
            return host->run_instructions(cpu, pc, steps, cap,
                write_epoch, dynamic_epoch, result, 0x80a302u, 0x80a30au);
        if (*pc != 0x80a2fcu)
            return false;
        const DirectFieldCallFlow wait = timing->run_call(cpu, pc, 0x80bf0bu, 2u,
            steps, cap, write_epoch, dynamic_epoch, result, Lufia2DecompRunRomCall);
        if (wait == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (wait != DIRECT_FIELD_CALL_HANDOFF ||
            !IsRecoveryFrameWait(*pc))
            return false;
    }
}
#endif

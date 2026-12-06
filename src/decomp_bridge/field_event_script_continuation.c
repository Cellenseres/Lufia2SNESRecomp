#include "field_event_script_continuation.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "direct_rom_tail.h"
#include "native_rom_control.h"
#include "sound_reply_continuation.h"

static int RunDueEventScriptSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned budget, long *steps) {
    (void)opcode;
    return lufia2_direct_continuation_runtime.run_continuation(
        registers, cpu, site, dynamic_epoch, write_epoch, true, budget, steps);
}

static bool ResumeDueEventScript(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    static const struct { uint32_t site, target; uint8_t frame_size; } child_calls[] = {
        {0x80cc35u, 0x80e8b9u, 2u},
        {0x80d319u, 0x80e8b9u, 2u},
        {0x80d516u, 0x80e8b9u, 2u},
        {0x80d519u, 0x80e9edu, 2u},
        {0x80d51cu, 0x80e92au, 2u},
        {0x80d51fu, 0x80e8b9u, 2u},
        {0x80d524u, 0x80e8b9u, 2u},
        {0x80d527u, 0x80e9edu, 2u},
        {0x80d52cu, 0x80d533u, 3u},
    };
    while ((*pc >= 0x80cc35u && *pc < 0x80cc42u) ||
        (*pc >= 0x80d319u && *pc <= 0x80d335u) ||
        (*pc >= 0x80d516u && *pc <= 0x80d530u)) {
        const uint32_t site = *pc;
        if (cpu->PB != 0x80u || cpu->DB != 0x8fu || cpu->S != 0x1ff3u)
            return false;
        unsigned child = 0u;
        while (child < sizeof child_calls / sizeof *child_calls && child_calls[child].site != site)
            ++child;
        if (child < sizeof child_calls / sizeof *child_calls) {
            const DirectFieldCallFlow flow = timing->run_call(cpu, pc, child_calls[child].target,
                child_calls[child].frame_size, steps, cap, write_epoch, dynamic_epoch, result,
                Lufia2DecompRunNativeRomControl);
            if (flow == DIRECT_FIELD_CALL_FINISHED || timing->finish_wait(cpu, *pc, *steps, cap, result))
                return true;
            if (flow != DIRECT_FIELD_CALL_NEXT)
                return false;
            continue;
        }
        Interp816 registers;
        uint8_t opcode;
        if (!timing->boundary_ready(cpu, site, 1u, *steps, cap) ||
            !timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
            ((opcode == 0x60u || opcode == 0x6bu) &&
                timing->owner_crossed(cpu->S + (opcode == 0x6bu ? 3u : 2u))))
            return false;
        timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
            write_epoch, dynamic_epoch, RunDueEventScriptSpan);
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    return false;
}

bool Lufia2ResumeFieldEventSoundReply(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    if (*pc != 0x809a0fu || stack != 0x1fe8u || !cpu->ram || cpu->DB != 0x8fu ||
        cpu->PB != 0x80u || !cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->ram[0x1feau] != 0x50u || cpu->ram[0x1febu] != 0x95u ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1feeu) != 0x848782u ||
        Lufia2DecompStackLongReturn(cpu->ram + 0x1ff1u) != 0x80d2c1u ||
        cpu->ram[0x1ff4u] != 0xeeu || cpu->ram[0x1ff5u] != 0xcbu)
        return false;
    if (Lufia2ResumeSoundCommandReply(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))
        return true;
    if (*pc != 0x848783u || cpu->S != 0x1ff0u)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, 0x848783u, 0x848789u))
        return true;
    if (*pc != 0x848789u || cpu->S != 0x1ff0u || timing->owner_crossed(cpu->S + 3u))
        return false;
    static const DirectRomStep event_return = {0x848789u, 0u, 0x6bu, 1u, 6u};
    if (Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &event_return, 1u))
        return true;
    if (*pc != 0x80d2c2u || cpu->S != 0x1ff3u)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, 0x80d2c2u, 0x80d2c5u))
        return true;
    if (*pc != 0x80cc35u || cpu->S != 0x1ff3u)
        return false;
    return ResumeDueEventScript(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result);
}

#endif

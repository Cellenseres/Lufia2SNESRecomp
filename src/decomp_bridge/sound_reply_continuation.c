#include "sound_reply_continuation.h"

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#include "direct_field_call.h"
#include "direct_rom_tail.h"

bool Lufia2DecompSoundBoundaryHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

bool Lufia2ResumeSoundCommandReply(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {
    const DirectContinuationRuntime *timing = &lufia2_direct_continuation_runtime;
    const uint16_t stack = cpu->S;
    if (*pc != 0x809a0fu || cpu->PB != 0x80u)
        return false;
    while (*pc >= 0x809a0fu && *pc <= 0x809a33u) {
        const uint32_t site = *pc;
        if (cpu->PB != 0x80u || cpu->S < stack || cpu->S > stack + 1u)
            return false;
        if (!timing->run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, Lufia2DecompSoundBoundaryHookOwned)) {
            Interp816 registers;
            uint8_t opcode;
            if (!Lufia2DirectFieldBoundaryReadyWithHook(cpu, site, 1u, *steps, cap,
                    Lufia2DecompSoundBoundaryHookOwned) ||
                !timing->read_accounted_opcode(cpu, site, &registers, &opcode) ||
                (opcode == 0x60u && (site != 0x809a33u || cpu->S != stack + 1u ||
                 timing->owner_crossed(cpu->S + 2u))) ||
                opcode == 0x20u || opcode == 0x22u || opcode == 0xfcu || opcode == 0x6bu || opcode == 0x40u)
                return false;
            timing->run_accounted_span(cpu, &registers, pc, opcode, steps, cap,
                write_epoch, dynamic_epoch, NULL);
        }
        if (timing->finish_wait(cpu, *pc, *steps, cap, result))
            return true;
    }
    if (*pc != 0x809551u || cpu->S != stack + 3u)
        return false;
    if (timing->run_instructions(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result,
            0x809551u, 0x809553u))
        return true;
    if (*pc != 0x809553u || cpu->S != stack + 5u || timing->owner_crossed(cpu->S + 3u))
        return false;
    static const DirectRomStep sound_return = {0x809553u, 0u, 0x6bu, 1u, 6u};
    return Lufia2RunDirectRomTail(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, &sound_return, 1u);
}
#endif

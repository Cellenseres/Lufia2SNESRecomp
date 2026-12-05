#include "nmi_prologue_sequence.h"

#include "frame_return_host.h"
#include "nmi_resume.h"

static InterpPreOpcodeHook NmiPrologueHook(uint32_t pc) {
    const FrameReturnHook *registered = FindFrameReturnHook(pc);
    return registered && Lufia2DecompNmiResumeHookOwned(pc, registered->hook)
        ? registered->hook : NULL;
}

long Lufia2RunDirectNmiPrologue(CpuState *cpu, uint32_t *pc,
    bool (*run_hook)(CpuState *, uint32_t *, InterpPreOpcodeHook)) {
    const InterpPreOpcodeHook entry = NmiPrologueHook(*pc);
    const InterpPreOpcodeHook prepare = NmiPrologueHook(0x808638u);
    if (!entry || !prepare)
        return 0;

    const uint8_t saved_bank = cpu->PB;
    cpu->PB = (uint8_t)(*pc >> 16);
    cpu_mirrors_to_p(cpu);
    if (!run_hook(cpu, pc, entry)) {
        cpu->PB = saved_bank;
        return 0;
    }
    /* Keep the original vector as the interrupt owner, including on soft reset. */
    return *pc == 0x808638u && run_hook(cpu, pc, prepare) ? 2 : 1;
}

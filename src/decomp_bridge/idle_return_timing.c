#include "idle_return_timing.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#include "bridge_call_frame.h"
#include "cpu_state_adapter.h"
#include "fixed_span_window.h"

static bool IdleReturnWindowSupported(const CpuState *cpu, uint32_t entry) {
    const unsigned budget = cpu_region_speed(entry) + 2u * 8u + 3u * 6u + LUFIA2_WRAM_REFRESH_CLOCKS;
    return cpu->host_return_valid == 2u &&
        cpu->coprocessor_master_cycles == cpu->master_cycles &&
        Lufia2TimingFitsBeforeBlankEdge(cpu, entry, 0x1ffdu, budget);
}

RecompReturn Lufia2TimedIdleReturn(CpuState *cpu, uint32_t entry,
    Lufia2IdleReturnRoutine run) {
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    if (!IdleReturnWindowSupported(cpu, entry))
        return Lufia2BridgeFallback(cpu, &frame, entry);
    const Lufia2Memory memory = {Lufia2BridgeReadByte, Lufia2BridgeWriteByte, cpu, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = run(&memory, &state);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == entry);
    /* Idle callbacks preserve registers; only synchronize flag mirrors. */
    cpu_mirrors_to_p(cpu);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, entry);
}
#endif

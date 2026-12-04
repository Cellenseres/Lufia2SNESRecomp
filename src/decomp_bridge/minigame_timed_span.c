#include "minigame_timed_span.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && \
    (defined(LUFIA2_HAVE_NATIVE_POKER_STAKE) || defined(LUFIA2_HAVE_NATIVE_POKER_ANIMATION) || \
     defined(LUFIA2_HAVE_NATIVE_POKER_RUN) || defined(LUFIA2_HAVE_NATIVE_POKER_PLAYER) || \
     defined(LUFIA2_HAVE_NATIVE_CARD_OPENING) || defined(LUFIA2_HAVE_NATIVE_ROUND_SELECTION) || \
     defined(LUFIA2_HAVE_NATIVE_BOARD_GROUP))
#include "cpu_state_adapter.h"
#include "menu_span_timing.h"

extern Snes *g_snes;

void Lufia2ResetMinigameTimedSpan(MinigameTimedSpan *clock) {
    clock->span = (FixedSpanClock){.cpu = clock->call.cpu, .bank = 0x840000u, .timing = clock->opcodes};
    clock->return_pc = 0u;
}

bool Lufia2PrepareMinigameTimedSpan(MinigameTimedSpan *clock, uint32_t entry) {
    const CpuState *cpu = clock->call.cpu;
    Lufia2ResetMinigameTimedSpan(clock);
    return g_snes && g_snes->cart && g_snes->cart->rom &&
        g_snes->cart->type == CART_LOROM && g_snes->cart->romSize >= 0x140000u &&
        entry >> 16 == 0x84u && Lufia2MenuSpanRegistersSupported(cpu) && cpu->DB == 0x7eu;
}

static uint8_t RunMinigameTimedChild(void *context, Lufia2CpuState *state,
                                 uint32_t target, uint32_t site, uint8_t frame_size) {
    MinigameTimedSpan *clock = context;
    assert(clock->span.index == clock->span.count && !clock->span.remaining);
    if (!Lufia2BridgePushedChild(&clock->call, state, target, site, frame_size))
        return 0u;
    const uint32_t landing = Lufia2BridgePushedReturnPc(site, frame_size);
    if (clock->prepare(clock, landing))
        return 1u;
    clock->call.unwound = (RecompReturn)((int)interp_tier_dispatch_tail(
        clock->call.cpu, landing, landing, clock->call.frame.entry_s, clock->call.frame.hrv) + 1);
    return 0u;
}

RecompReturn Lufia2RunMinigameTimedSpan(CpuState *cpu, uint32_t entry, MinigameTimedFunction run,
                                    MinigameTimedSpan *clock) {
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    clock->call = (ActorPushedCall){cpu, frame, RECOMP_RETURN_NORMAL};
    if (!run || cpu->host_return_valid != 2u || !clock->prepare(clock, entry))
        return Lufia2BridgeFallback(cpu, &frame, entry);
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock->span,
        clock->checkpoint, clock->checkpoint ? &clock->span : NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = run(&memory, &state, RunMinigameTimedChild, clock);
    if (result.flow == LUFIA2_EXECUTION_CHILD_UNWOUND)
        return (RecompReturn)((int)clock->call.unwound - 1);
    Lufia2BridgeStoreCpuState(cpu, &state);
    if (result.flow != LUFIA2_EXECUTION_RETURNED)
        return interp_tier_dispatch_tail(cpu, result.pc, result.pc, frame.entry_s, frame.hrv);
    BeginFixedSpanOpcode(&clock->span);
    assert(clock->return_pc == result.pc && clock->span.index == clock->span.count && !clock->span.remaining);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}
#endif

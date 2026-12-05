#include "main_menu_hooks.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && \
    (defined(LUFIA2_HAVE_NATIVE_MEMBER_SCREENS) || defined(LUFIA2_HAVE_NATIVE_MAIN_MENUS))
#include "cpu_state_adapter.h"
#include "lufia2/menu.h"
#include "menu_interaction_hooks.h"
#include "nmi_hooks.h"

RecompReturn Lufia2DispatchMainMenuSelection(CpuState *cpu,
    const ActorBridgeFrame *frame) {
    const Lufia2Memory memory = {Lufia2BridgeReadByte, Lufia2BridgeWriteByte, cpu,
        Lufia2BridgeExecutionCheckpoint, cpu};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result =
        Lufia2MenuDispatchMainSelection(&memory, &state);
    Lufia2BridgeStoreCpuState(cpu, &state);
    if (result.flow == LUFIA2_EXECUTION_BOUNDARY) {
        cpu->PB = state.program_bank;
#if defined(LUFIA2_HAVE_NATIVE_MEMBER_SCREENS)
        if ((result.pc == 0x82b2feu || result.pc == 0x82b370u) &&
            cpu->S == frame->entry_s && cpu_dispatch_has_entry(cpu, result.pc)) {
            cpu->host_return_valid = frame->hrv;
            return Lufia2TimedMemberScreen(cpu, result.pc);
        }
#endif
#if defined(LUFIA2_HAVE_NATIVE_MAIN_MENUS)
        if ((result.pc == 0x82bf13u || result.pc == 0x82bfc5u ||
             result.pc == 0x82a88eu) && cpu->S == frame->entry_s &&
            cpu_dispatch_has_entry(cpu, result.pc)) {
            cpu->host_return_valid = frame->hrv;
            return Lufia2TimedMainMenu(cpu, result.pc);
        }
#endif
        return interp_tier_dispatch_tail(cpu, result.pc, result.pc,
            frame->entry_s, frame->hrv);
    }
    return Lufia2BridgeReturnFrame(cpu, frame, 2u, result.pc);
}
#endif

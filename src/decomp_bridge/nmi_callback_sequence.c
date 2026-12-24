#include "nmi_callback_sequence.h"

#include <assert.h>

#include "direct_nmi_runtime.h"
#include "frame_register_boundaries.h"
#include "frame_returns.h"
#include "frame_return_host.h"
#include "native_continuation.h"
#include "native_span_bus.h"
#include "nmi_child_call.h"
#include "nmi_owner.h"
#include "nmi_resume.h"
#include "nmi_runtime_entry.h"

#if defined(LUFIA2_HAVE_DIRECT_NMI_CIRCLE_WINDOW)
#include "nmi_circle_window.h"
#endif

#if defined(LUFIA2_HAVE_NATIVE_NMI_RESTORE_CLOCK)
bool Lufia2BridgeRunDirectNmiReturn(CpuState *cpu, uint32_t *pc, long *steps) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || SNESRECOMP_REVERSE_DEBUG
    (void)cpu;
    (void)pc;
    (void)steps;
    return false;
#else
    if (*pc == 0x808699u &&
        (*steps >= lufia2_direct_nmi_runtime.step_cap() || !Lufia2DecompNmiTickReady(cpu) ||
         !Lufia2DecompFrameRangeAllows(*pc, 0x80869bu, Lufia2DecompNmiResumeHookOwned) ||
         !Lufia2BridgeRunDirectNmiOwnedHook(cpu, pc, steps)))
        return false;
    if (*pc != 0x80869bu || !Lufia2BridgeRunDirectNmiOwnedHook(cpu, pc, steps) || *pc != 0x8086bfu ||
        *steps >= lufia2_direct_nmi_runtime.step_cap() || cpu->S < 0x1f02u || cpu->S > 0x1ffcu ||
        !Lufia2DecompFrameRangeQuiet(*pc, *pc + 1u))
        return false;

    Interp816 registers = lufia2_direct_nmi_runtime.make_registers(cpu, *pc, true);
    unsigned rom_offset;
    if (!Lufia2DecompPlainRomOpcode(&registers, *pc, 0x40u, 1u, &rom_offset))
        return false;
    lufia2_direct_nmi_runtime.run_stack_opcode(cpu, &registers, *pc);
    lufia2_frame_return_host.flush_apu(cpu);
    return true;
#endif
}
#endif

#if !defined(SNES_COSIM) && !defined(SNESRECOMP_INTERP_PROFILE) && !SNESRECOMP_REVERSE_DEBUG
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_CONTROL_STEPS)
static bool RunDirectNmiBattleReturn(CpuState *cpu, uint32_t *pc, long *steps) {
    const uint32_t site = *pc;
    const uint16_t stack = cpu->S;
    const bool far = site == 0x858e97u;
    const bool timed_return = site == 0x85a76du || site == 0x85a932u ||
        site == 0x85a971u || site == 0x85b01du || site == 0x85b1cdu;
    if (!DirectNmiStackReady(cpu) || cpu->PB != 0x85u || stack < 0x1f02u || stack >= 0x1ffcu ||
        *steps >= lufia2_direct_nmi_runtime.step_cap() || !Lufia2DecompFrameRangeQuiet(site, site + 1u))
        return false;
    const uint16_t stacked_return = cpu->ram[stack + 1u] | (uint16_t)(cpu->ram[stack + 2u] << 8);
    const uint16_t expected = (site == 0x85aa7eu || timed_return)
        ? 0x8f3bu : 0x8e78u;
    if (far ? (cpu->ram[stack + 3u] != 0x80u ||
               (stacked_return != 0x006au && stacked_return != 0x006fu))
            : stacked_return != expected)
        return false;

    Interp816 registers = lufia2_direct_nmi_runtime.make_registers(cpu, site, true);
    unsigned rom_offset;
    if ((timed_return && (!registers.mf || registers.xf || registers.waiting ||
                             registers.stopped || registers.nmiWanted || registers.irqWanted)) ||
        !Lufia2DecompPlainRomOpcode(&registers, site, far ? 0x6bu : 0x60u, 1u, &rom_offset))
        return false;
    const uint8_t opcode = lufia2_direct_nmi_runtime.begin_opcode(cpu, site);
    const unsigned cycles = timed_return
        ? Lufia2DecompRunReturn(&registers, site, opcode, false, true, false)
        : Lufia2DecompRunFrameRegisterBoundary(&registers, site, opcode);
    assert(cycles == 6u);
    lufia2_direct_nmi_runtime.finish_opcode(cpu, &registers, cycles);
    *pc = (uint32_t)registers.k << 16 | registers.pc;
    ++*steps;
    return true;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TIMER_CALLS) && defined(LUFIA2_HAVE_NATIVE_BATTLE_TIMER_STEPS)
static bool RunDirectNmiTimerInstruction(CpuState *cpu, uint32_t *pc, long *steps) {
    const uint32_t site = *pc;
    if (!DirectNmiStackReady(cpu) || cpu->PB != 0x85u || cpu->DB != 0x85u ||
        !cpu->m_flag || cpu->D || cpu->_flag_D || cpu->S < 0x1f20u || cpu->S > 0x1ff8u ||
        cpu->ram[cpu->S + 1u] != 0x78u || cpu->ram[cpu->S + 2u] != 0x8eu ||
        *steps >= lufia2_direct_nmi_runtime.step_cap() ||
        !Lufia2DecompFrameRangeAllows(site, site + 1u, Lufia2DecompNmiBattleHookOwned))
        return false;
    Interp816 registers = lufia2_direct_nmi_runtime.make_registers(cpu, site, true);
    uint8_t opcode;
    if (registers.waiting || registers.stopped || registers.nmiWanted || registers.irqWanted ||
        !Lufia2FindNativeOpcode(cpu, site, &opcode) ||
        opcode == 0x20u || opcode == 0x22u || opcode == 0xfcu ||
        opcode == 0x40u || opcode == 0x60u || opcode == 0x6bu)
        return false;
    registers.read_word = lufia2_nmi_entry_host.read_word;
    registers.write_word = lufia2_nmi_entry_host.write_word;
    lufia2_direct_nmi_runtime.begin_opcode(cpu, site);
    const unsigned cycles = Lufia2RunRecompiledInstruction(&registers, opcode);
    lufia2_direct_nmi_runtime.finish_opcode(cpu, &registers, cycles);
    *pc = ((uint32_t)registers.k << 16) | registers.pc;
    ++*steps;
    return true;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_NMI_CALLBACK_BOUNDARIES)
static uint32_t DirectNmiCallbackTarget(const CpuState *cpu, uint32_t pc) {
    if (!DirectNmiStackReady(cpu) || cpu->PB != 0x80u)
        return 0u;
    const uint8_t *code = cpu->ram + (uint16_t)pc;
    if (code[0] != 0x22u || code[4] != 0x60u)
        return 0u;
    const uint32_t target = (uint32_t)code[3] << 16 | (uint16_t)(code[2] << 8 | code[1]);
    switch (target) {
    case 0x8092a4u: case 0x82939cu: case 0x839fa9u:
    case 0x858dc5u: case 0x8681a9u: case 0x86cef6u:
        return target;
    default:
        return 0u;
    }
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_NMI_CALLBACK_BOUNDARIES) || defined(LUFIA2_HAVE_NATIVE_NMI_CHILD_BOUNDARIES)
static bool RunDirectNmiCallbackReturn(CpuState *cpu, uint32_t *pc, long *steps, uint16_t return_pc) {
    const uint16_t stack = cpu->S;
    if (!DirectNmiStackReady(cpu) || stack < 0x1f02u || stack >= 0x1ffcu ||
        *steps >= lufia2_direct_nmi_runtime.step_cap() || !Lufia2DecompFrameRangeQuiet(*pc, *pc + 1u))
        return false;
    const uint16_t stacked_return = cpu->ram[stack + 1u] | (uint16_t)(cpu->ram[stack + 2u] << 8);
    if (stacked_return + 1u != return_pc)
        return false;

    Interp816 registers = lufia2_direct_nmi_runtime.make_registers(cpu, *pc, true);
    /* A paired WRAM callback can leave the callee's bank in CpuState. */
    registers.k = 0x80u;
    if (*pc >= 0x808000u) {
        unsigned rom_offset;
        if (cpu->PB != 0x80u ||
            !Lufia2DecompPlainRomOpcode(&registers, *pc, 0x60u, 1u, &rom_offset))
            return false;
    } else if (cpu->ram[(uint16_t)*pc] != 0x60u) {
        return false;
    }
    const uint8_t opcode = lufia2_direct_nmi_runtime.begin_opcode(cpu, *pc);
    const unsigned cycles = Lufia2DecompNmiRunCallBoundary(&registers, *pc, opcode, 1, 0, 0);
    assert(cycles == 6u);
    lufia2_direct_nmi_runtime.finish_opcode(cpu, &registers, cycles);
    assert(registers.k == 0x80u && registers.pc == return_pc);
    *pc = 0x800000u | return_pc;
    ++*steps;
    return true;
}
#endif
#endif

int Lufia2DecompRunDirectNmiCallbacks(CpuState *cpu, uint32_t *pc, long *steps) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || SNESRECOMP_REVERSE_DEBUG
    (void)cpu;
    (void)pc;
    (void)steps;
    return 0;
#else
    for (;;) {
        const uint32_t site = *pc;
        uint32_t target;
        switch (site) {
#if defined(LUFIA2_HAVE_DIRECT_NMI_CIRCLE_WINDOW)
        case 0x85b208u: {
            const int done = Lufia2RunDirectNmiCircleWindow(cpu, pc, steps);
            if (done || *pc != 0x858f3cu)
                return done;
            continue;
        }
#endif
        case 0x85a736u: case 0x85a8e7u:
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_HDMA_BUILDERS)
        case 0x85afe0u: case 0x85b1a4u:
#endif
#if defined(LUFIA2_HAVE_NATIVE_RIPPLE_WORD_STEPS)
        case 0x85aa61u:
#if defined(LUFIA2_HAVE_NATIVE_RIPPLE_WORD_PHASES)
        case 0x85aa3du: case 0x85aa74u:
#endif
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TIMER_CALLS)
        case 0x858f1bu:
            if (Lufia2BridgeRunDirectNmiOwnedHook(cpu, pc, steps))
                continue;
            return 0;
        case 0x858f3cu:
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TIMER_STEPS)
        case 0x858f1fu: case 0x858f3eu:
#endif
            if (Lufia2BridgeRunDirectNmiOwnedHook(cpu, pc, steps))
                continue;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TIMER_STEPS)
            if (RunDirectNmiTimerInstruction(cpu, pc, steps))
                continue;
            return 0;
        case 0x858f22u: case 0x858f24u: case 0x858f27u:
        case 0x858f3fu: case 0x858f40u: case 0x858f42u: case 0x858f43u:
        case 0x858f45u: case 0x858f47u:
            if (RunDirectNmiTimerInstruction(cpu, pc, steps))
                continue;
#endif
            return 0;
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_NMI_CALLBACKS)
        case 0x858e79u: case 0x858e7cu: case 0x858e8eu:
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_SCROLL_FRONTS)
        case 0x8087a7u: case 0x8087c4u: case 0x8087cfu: case 0x8087dau: case 0x8087e5u:
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_SCROLL_PAIRS) && \
    defined(LUFIA2_HAVE_NATIVE_NMI_RESTORE_CLOCK) && defined(LUFIA2_HAVE_NATIVE_NMI_DISPLAY_CLOCK)
        case 0x8087b2u:
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_LISTED_DMA_PREPARE)
        case 0x8087c8u: case 0x8087d3u: case 0x8087deu: case 0x8087e9u:
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_SCROLL_FINISH)
        case 0x8087f3u:
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_TILEMAP_STEPS)
        case 0x8087fcu: case 0x80880du: case 0x80881cu: case 0x808829u:
#if defined(LUFIA2_HAVE_NATIVE_NMI_TILEMAP_LOADS)
        case 0x808802u: case 0x808811u: case 0x808820u:
#endif
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_UPLOAD_CHECKS)
        case 0x808706u: case 0x808736u:
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_DMA_SETUP)
        case 0x80870cu: case 0x80873cu:
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_JOYPAD_GATE)
        case 0x808765u:
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_PAD_STEPS)
        case 0x808770u:
#endif
#if defined(LUFIA2_HAVE_NATIVE_SCREEN_FADE_REQUEST)
        case 0x8086c1u:
#endif
#if defined(LUFIA2_HAVE_NATIVE_SCREEN_FADE_STEPS)
        case 0x8086c6u: case 0x8086dbu: case 0x8086f2u:
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_DISPLAY_CLOCK)
        case 0x808664u:
#endif
        case 0x80864cu: case 0x808653u: case 0x80865au:
            if (Lufia2BridgeRunDirectNmiOwnedHook(cpu, pc, steps))
                continue;
            return 0;
#if defined(LUFIA2_HAVE_DIRECT_NMI_BATTLE_MESSAGE)
        case 0x85ab28u: case 0x85ab2au: case 0x85ab2fu: case 0x85ab34u:
        case 0x85ab52u: case 0x85ab53u: case 0x85ab5au:
            if (Lufia2BridgeRunDirectNmiBattleMessage(cpu, pc, steps))
                continue;
            return 0;
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_CONTROL_STEPS)
        case 0x858e97u: case 0x858f49u: case 0x85aa7eu:
        case 0x85a76du: case 0x85a932u: case 0x85a971u:
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_HDMA_BUILDERS)
        case 0x85b01du: case 0x85b1cdu:
#endif
            if (RunDirectNmiBattleReturn(cpu, pc, steps))
                continue;
            return 0;
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_RESTORE_CLOCK)
        case 0x808699u:
            return Lufia2BridgeRunDirectNmiReturn(cpu, pc, steps);
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_CALLBACK_BOUNDARIES)
        case 0x800067u: case 0x80006cu:
            target = DirectNmiCallbackTarget(cpu, site);
            if (!target)
                return 0;
            break;
        case 0x80006bu: case 0x800070u:
            if (RunDirectNmiCallbackReturn(cpu, pc, steps, site == 0x80006bu ? 0x8653u : 0x865au))
                continue;
            return 0;
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_CHILD_BOUNDARIES)
        case 0x808702u:
            if (RunDirectNmiCallbackReturn(cpu, pc, steps, 0x8664u))
                continue;
            return 0;
        case 0x80882du:
            if (RunDirectNmiCallbackReturn(cpu, pc, steps, 0x87f3u))
                continue;
            return 0;
        case 0x80880bu: case 0x80881au:
            if (Lufia2RunDirectNmiTilemapReadback(cpu, pc, steps))
                continue;
            return 0;
        case 0x8087ccu: case 0x8087d7u: case 0x8087e2u: case 0x8087edu:
            target = 0x80884fu;
            break;
        case 0x8087f0u: target = 0x8087fcu; break;
        case 0x808808u: case 0x808817u: case 0x808826u:
            target = 0x80882eu;
            break;
#endif
        case 0x808650u: target = 0x800067u; break;
        case 0x808657u: target = 0x80006cu; break;
        case 0x80865eu: target = 0x8087a7u; break;
        case 0x808661u: target = 0x8086c1u; break;
        default:
#if defined(LUFIA2_HAVE_NATIVE_NMI_CONTROL_STEPS)
            if (Lufia2RunDirectNmiUploadRegister(cpu, pc, steps))
                continue;
#endif
            return 0;
        }
        const int done = Lufia2BridgeRunDirectNmiCall(cpu, pc, steps, target);
        if (done || *pc == site)
            return done;
    }
#endif
}

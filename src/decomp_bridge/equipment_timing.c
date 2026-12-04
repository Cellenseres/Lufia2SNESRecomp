#include "equipment_resume.h"

#include "bridge_call_frame.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#include "common_rtl.h"
#include "cpu_state_adapter.h"
#include "fixed_span_window.h"
#include "lufia2/menu_equipment_commands.h"

typedef Lufia2ExecutionResult (*EquipmentRoutine)(
    const Lufia2Memory *, Lufia2CpuState *, Lufia2PushedChildCall, void *);

enum { EQUIPMENT_CLOCK_CAPACITY = 48u };

typedef struct EquipmentCallClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[EQUIPMENT_CLOCK_CAPACITY];
    ActorPushedCall call;
    uint32_t entry;
    uint32_t next;
    bool returning;
} EquipmentCallClock;

static void EquipmentClockOpcode(EquipmentCallClock *clock, uint16_t pc,
                                 unsigned fetched, unsigned cycles, unsigned data) {
    assert(clock->span.count < EQUIPMENT_CLOCK_CAPACITY);
    clock->timing[clock->span.count++] =
        (FixedSpanOpcode){pc, (uint8_t)fetched, (uint8_t)cycles, (uint8_t)data};
}

static void EquipmentClockNearCall(EquipmentCallClock *clock, uint16_t pc) {
    EquipmentClockOpcode(clock, pc, 3u, 6u, 2u);
}

static void EquipmentClockLongCall(EquipmentCallClock *clock, uint16_t pc) {
    EquipmentClockOpcode(clock, pc, 4u, 8u, 3u);
}

static void EquipmentClockJump(EquipmentCallClock *clock, uint16_t pc) {
    EquipmentClockOpcode(clock, pc, 3u, 3u, 0u);
}

static bool EquipmentClockRegistersSupported(const CpuState *cpu) {
    return cpu->ram && cpu->PB == 0x82u && !cpu->emulation && cpu->m_flag <= 1u &&
        !cpu->x_flag && !cpu->D && !cpu->_flag_D &&
        (cpu->DB == 0x7eu || (cpu->DB & 0x7fu) < 0x40u) &&
        cpu->S >= 0x1f20u && cpu->S <= 0x1ffcu;
}

static bool EquipmentClockWindowSupported(const EquipmentCallClock *clock) {
    const CpuState *cpu = clock->call.cpu;
    if (!EquipmentClockRegistersSupported(cpu) ||
        cpu->coprocessor_master_cycles != cpu->master_cycles)
        return false;
    unsigned budget = clock->returning
        ? cpu_region_speed(clock->next) + 2u * 8u + 3u * 6u : 0u;
    budget = Lufia2FixedSpanBudgetWithRefresh(&clock->span, budget);
    if (!budget || cpu->master_cycles > UINT64_MAX - budget ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, 0x820000u, 0x1ffcu, true,
                                             LUFIA2_SCANLINE_CLOCKS - 1u, budget))
        return false;
    if (g_snes->vPos < 225u) {
        const unsigned until_vblank =
            (225u - g_snes->vPos) * LUFIA2_SCANLINE_CLOCKS - g_snes->hPos;
        if (!g_snes->hdmaBeamOff || until_vblank < budget)
            return false;
    } else if (g_snes->vPos >= 262u ||
               (262u - g_snes->vPos) * LUFIA2_SCANLINE_CLOCKS - g_snes->hPos <= budget) {
        return false;
    }
    return Lufia2RuntimeRefreshAligned(cpu);
}

static bool PrepareEquipmentScrollClock(EquipmentCallClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    switch (pc) {
    case 0xbd02u: {
        const bool scrolling =
            ((uint8_t)(cpu->ram[0x14b5u] - cpu->ram[0x14b7u]) & 0x80u) != 0u;
        EquipmentClockOpcode(clock, 0xbd02u, 3u, 4u, 1u);
        EquipmentClockOpcode(clock, 0xbd05u, 3u, 4u, 1u);
        EquipmentClockOpcode(clock, 0xbd08u, 2u, scrolling ? 3u : 2u, 0u);
        if (scrolling) {
            EquipmentClockOpcode(clock, 0xbd0du, 3u, 4u, 1u);
            EquipmentClockOpcode(clock, 0xbd10u, 1u, 2u, 0u);
            EquipmentClockOpcode(clock, 0xbd11u, 2u, 2u, 0u);
            EquipmentClockOpcode(clock, 0xbd13u, 2u, 3u, 1u);
            EquipmentClockOpcode(clock, 0xbd15u, 2u, 3u, 1u);
            EquipmentClockNearCall(clock, 0xbd17u);
        } else {
            EquipmentClockJump(clock, 0xbd0au);
            EquipmentClockOpcode(clock, 0xbd45u, 2u, 3u, 0u);
            clock->returning = true;
            clock->next = 0x82bd47u;
        }
        break;
    }
    case 0xbd1au:
        EquipmentClockOpcode(clock, 0xbd1au, 3u, 6u, 2u);
        EquipmentClockOpcode(clock, 0xbd1du, 2u, 2u, 0u);
        EquipmentClockOpcode(clock, 0xbd1fu, 3u, 4u, 1u);
        EquipmentClockLongCall(clock, 0xbd22u);
        break;
    case 0xbd26u:
    case 0xbd2fu:
        EquipmentClockOpcode(clock, pc, 2u, 2u, 0u);
        EquipmentClockOpcode(clock, pc + 2u, 3u, 4u, 1u);
        EquipmentClockLongCall(clock, pc + 5u);
        break;
    case 0xbd38u:
        EquipmentClockNearCall(clock, 0xbd38u);
        break;
    case 0xbd3bu:
        EquipmentClockOpcode(clock, 0xbd3bu, 2u, 2u, 0u);
        EquipmentClockOpcode(clock, 0xbd3du, 3u, 4u, 1u);
        EquipmentClockOpcode(clock, 0xbd40u, 2u, 3u, 0u);
        EquipmentClockOpcode(clock, 0xbd42u, 3u, 8u, 4u);
        EquipmentClockOpcode(clock, 0xbd45u, 2u, 3u, 0u);
        clock->returning = true;
        clock->next = 0x82bd47u;
        break;
    default:
        return false;
    }
    return true;
}

static void EquipmentClockBeginPreview(EquipmentCallClock *clock) {
    EquipmentClockOpcode(clock, 0xb950u, 3u, 3u, 0u);
    EquipmentClockNearCall(clock, 0xb953u);
}

static void EquipmentClockReadInput(EquipmentCallClock *clock, bool resetting) {
    EquipmentClockOpcode(clock, resetting ? 0xb939u : 0xb93du, 2u, 2u, 0u);
    EquipmentClockOpcode(clock, resetting ? 0xb93bu : 0xb93fu, 2u, 3u, 0u);
    EquipmentClockNearCall(clock, 0xb916u);
}

static void EquipmentClockCancel(EquipmentCallClock *clock) {
    EquipmentClockOpcode(clock, 0xb9f9u, 2u, 2u, 0u);
    EquipmentClockOpcode(clock, 0xb9fbu, 3u, 3u, 0u);
    EquipmentClockOpcode(clock, 0xb9feu, 3u, 3u, 0u);
    EquipmentClockNearCall(clock, 0xba01u);
}

static void EquipmentClockConfirmSound(EquipmentCallClock *clock) {
    EquipmentClockOpcode(clock, 0xb9cbu, 2u, 2u, 0u);
    EquipmentClockLongCall(clock, 0xb9cdu);
}

static void EquipmentClockRejectChoice(EquipmentCallClock *clock) {
    EquipmentClockNearCall(clock, 0xb9f3u);
}

static void EquipmentClockPlanCommand(EquipmentCallClock *clock, unsigned command) {
    static const uint8_t commands[] = {1u, 2u, 3u, 4u, 6u, 7u, 10u, 11u};
    for (unsigned i = 0u; i < 8u; ++i) {
        const uint16_t pc = (uint16_t)(0xb919u + i * 4u);
        EquipmentClockOpcode(clock, pc, 2u, 2u, 0u);
        EquipmentClockOpcode(clock, pc + 2u, 2u, command == commands[i] ? 3u : 2u, 0u);
        if (command == commands[i])
            break;
    }
    switch (command) {
    case 1u:
        EquipmentClockBeginPreview(clock);
        break;
    case 2u:
        EquipmentClockOpcode(clock, 0xb99cu, 2u, 3u, 0u);
        EquipmentClockOpcode(clock, 0xb99eu, 3u, 5u, 2u);
        EquipmentClockNearCall(clock, 0xb9a1u);
        break;
    case 3u:
        EquipmentClockJump(clock, 0xb941u);
        EquipmentClockCancel(clock);
        break;
    case 4u:
        EquipmentClockJump(clock, 0xb944u);
        EquipmentClockNearCall(clock, 0xba2cu);
        break;
    case 6u:
    case 7u:
        EquipmentClockJump(clock, 0xb947u);
        EquipmentClockOpcode(clock, 0xba4cu, 2u, 2u, 0u);
        EquipmentClockOpcode(clock, 0xba4eu, 1u, 2u, 0u);
        EquipmentClockNearCall(clock, 0xba4fu);
        break;
    case 10u:
        EquipmentClockJump(clock, 0xb94au);
        EquipmentClockNearCall(clock, 0xba1du);
        break;
    case 11u:
        EquipmentClockJump(clock, 0xb94du);
        EquipmentClockNearCall(clock, 0xba23u);
        break;
    default:
        EquipmentClockReadInput(clock, true);
        break;
    }
}

static bool EquipmentClockPackedReadSupported(const CpuState *cpu) {
    return cpu->DB == 0x7eu || cpu->X <= 0x1571u;
}

static bool PrepareEquipmentPickerClock(EquipmentCallClock *clock, uint16_t pc) {
    const CpuState *cpu = clock->call.cpu;
    switch (pc) {
    case 0xb907u:
        EquipmentClockOpcode(clock, 0xb907u, 2u, 2u, 0u);
        EquipmentClockLongCall(clock, 0xb909u);
        break;
    case 0xb90du:
    case 0xb910u:
    case 0xb956u:
    case 0xb9d1u:
    case 0xb9dau:
    case 0xb9ecu:
    case 0xb9efu:
    case 0xba04u:
    case 0xba5du:
        EquipmentClockNearCall(clock, pc);
        break;
    case 0xb913u:
    case 0xba29u:
        EquipmentClockJump(clock, pc);
        EquipmentClockBeginPreview(clock);
        break;
    case 0xb919u:
        EquipmentClockPlanCommand(clock, cpu->A & 0xffu);
        break;
    case 0xb959u:
        EquipmentClockOpcode(clock, pc, 2u, cpu->_flag_C ? 3u : 2u, 0u);
        if (cpu->_flag_C) {
            EquipmentClockOpcode(clock, 0xb985u, 2u, 2u, 0u);
            EquipmentClockOpcode(clock, 0xb987u, 3u, 4u, 1u);
            EquipmentClockOpcode(clock, 0xb98au, 2u, 2u, 0u);
            EquipmentClockOpcode(clock, 0xb98cu, 2u, 3u, 1u);
            EquipmentClockOpcode(clock, 0xb98eu, 3u, 3u, 0u);
            EquipmentClockLongCall(clock, 0xb991u);
        } else {
            if (!EquipmentClockPackedReadSupported(cpu))
                return false;
            EquipmentClockOpcode(clock, 0xb95bu, 1u, 2u, 0u);
            EquipmentClockOpcode(clock, 0xb95cu, 3u,
                5u + ((0x0a8du + cpu->X) >> 8u != 0x0au), 2u);
            EquipmentClockOpcode(clock, 0xb95fu, 3u, 5u, 2u);
            EquipmentClockOpcode(clock, 0xb962u, 3u, 4u, 1u);
            EquipmentClockNearCall(clock, 0xb965u);
        }
        break;
    case 0xb968u:
    case 0xb9d4u:
        EquipmentClockOpcode(clock, pc, 2u, 4u, 2u);
        EquipmentClockLongCall(clock, pc + 2u);
        break;
    case 0xb96eu:
        EquipmentClockOpcode(clock, 0xb96eu, 2u, 2u, 0u);
        EquipmentClockOpcode(clock, 0xb970u, 3u, 4u, 1u);
        EquipmentClockOpcode(clock, 0xb973u, 3u, 3u, 0u);
        EquipmentClockOpcode(clock, 0xb976u, 2u, 4u, 2u);
        EquipmentClockOpcode(clock, 0xb978u, 2u, 2u, 0u);
        EquipmentClockOpcode(clock, 0xb97au, 2u, 3u, 1u);
        EquipmentClockOpcode(clock, 0xb97cu, 3u, 3u, 0u);
        EquipmentClockLongCall(clock, 0xb97fu);
        break;
    case 0xb983u:
        EquipmentClockOpcode(clock, 0xb983u, 2u, 3u, 0u);
        EquipmentClockOpcode(clock, 0xb995u, 2u, 2u, 0u);
        EquipmentClockOpcode(clock, 0xb997u, 2u, 5u, 2u);
        EquipmentClockJump(clock, 0xb999u);
        EquipmentClockReadInput(clock, false);
        break;
    case 0xb995u:
        EquipmentClockOpcode(clock, 0xb995u, 2u, 2u, 0u);
        EquipmentClockOpcode(clock, 0xb997u, 2u, 5u, 2u);
        EquipmentClockJump(clock, 0xb999u);
        EquipmentClockReadInput(clock, false);
        break;
    case 0xb9a4u:
        EquipmentClockOpcode(clock, 0xb9a4u, 2u, 3u, 0u);
        EquipmentClockOpcode(clock, 0xb9a6u, 2u, cpu->_flag_C ? 3u : 2u, 0u);
        if (cpu->_flag_C)
            EquipmentClockRejectChoice(clock);
        else
            EquipmentClockNearCall(clock, 0xb9a8u);
        break;
    case 0xb9abu: {
        const unsigned status = cpu->A & 0xffu;
        EquipmentClockOpcode(clock, 0xb9abu, 2u, 2u, 0u);
        EquipmentClockOpcode(clock, 0xb9adu, 2u, status == 1u ? 3u : 2u, 0u);
        if (status == 1u) {
            EquipmentClockRejectChoice(clock);
        } else {
            EquipmentClockOpcode(clock, 0xb9afu, 2u, 2u, 0u);
            EquipmentClockOpcode(clock, 0xb9b1u, 2u, status == 2u ? 3u : 2u, 0u);
            EquipmentClockOpcode(clock, status == 2u ? 0xb9beu : 0xb9b3u, 2u, 3u, 0u);
            if (status == 2u) {
                EquipmentClockOpcode(clock, 0xb9c0u, 3u, 5u, 2u);
                EquipmentClockOpcode(clock, 0xb9c3u, 1u, 2u, 0u);
                EquipmentClockNearCall(clock, 0xb9c4u);
            } else {
                EquipmentClockNearCall(clock, 0xb9b5u);
            }
        }
        break;
    }
    case 0xb9b8u:
    case 0xb9c7u:
        EquipmentClockOpcode(clock, pc, 2u, 3u, 0u);
        EquipmentClockOpcode(clock, pc + 2u, 2u, cpu->_flag_C ? 3u : 2u, 0u);
        if (cpu->_flag_C) {
            EquipmentClockRejectChoice(clock);
        } else {
            if (pc == 0xb9b8u)
                EquipmentClockOpcode(clock, 0xb9bcu, 2u, 3u, 0u);
            EquipmentClockConfirmSound(clock);
        }
        break;
    case 0xb9ddu:
        EquipmentClockOpcode(clock, 0xb9ddu, 3u, 3u, 0u);
        EquipmentClockOpcode(clock, 0xb9e0u, 3u, 5u, 2u);
        EquipmentClockOpcode(clock, 0xb9e3u, 3u, 5u, 2u);
        EquipmentClockOpcode(clock, 0xb9e6u, 3u, 4u, 1u);
        EquipmentClockNearCall(clock, 0xb9e9u);
        break;
    case 0xb9f2u:
        clock->returning = true;
        break;
    case 0xb9f6u:
        EquipmentClockJump(clock, pc);
        EquipmentClockReadInput(clock, false);
        break;
    case 0xba07u:
        EquipmentClockOpcode(clock, 0xba07u, 2u, 2u, 0u);
        EquipmentClockOpcode(clock, 0xba09u, 2u, 5u, 2u);
        clock->next = 0x82ba0bu;
        clock->returning = true;
        break;
    case 0xba20u:
        EquipmentClockJump(clock, pc);
        EquipmentClockNearCall(clock, 0xba26u);
        break;
    case 0xba26u:
        EquipmentClockNearCall(clock, pc);
        break;
    case 0xba2fu:
        EquipmentClockOpcode(clock, 0xba2fu, 2u, 2u, 0u);
        EquipmentClockOpcode(clock, 0xba31u, 2u, (cpu->A & 0xffu) == 2u ? 3u : 2u, 0u);
        if ((cpu->A & 0xffu) == 2u) {
            EquipmentClockJump(clock, 0xba49u);
            EquipmentClockReadInput(clock, true);
        } else {
            if (!EquipmentClockPackedReadSupported(cpu))
                return false;
            EquipmentClockOpcode(clock, 0xba33u, 2u, 3u, 0u);
            EquipmentClockOpcode(clock, 0xba35u, 3u,
                5u + ((0x0a8du + cpu->X) >> 8u != 0x0au), 2u);
            EquipmentClockOpcode(clock, 0xba38u, 3u, 3u, 0u);
            EquipmentClockOpcode(clock, 0xba3bu, 3u, 5u, 2u);
            EquipmentClockOpcode(clock, 0xba3eu, 2u, 3u, 0u);
            EquipmentClockOpcode(clock, 0xba40u, 3u, 3u, 0u);
            EquipmentClockOpcode(clock, 0xba43u, 3u, 3u, 0u);
            EquipmentClockNearCall(clock, 0xba46u);
        }
        break;
    case 0xba49u:
        EquipmentClockJump(clock, pc);
        EquipmentClockReadInput(clock, true);
        break;
    case 0xba52u:
        EquipmentClockOpcode(clock, pc, 2u, 2u, 0u);
        EquipmentClockNearCall(clock, 0xba54u);
        break;
    case 0xba57u:
        EquipmentClockOpcode(clock, pc, 3u, 4u, 1u);
        EquipmentClockNearCall(clock, 0xba5au);
        break;
    case 0xba60u:
        EquipmentClockOpcode(clock, pc, 2u, 3u, 1u);
        EquipmentClockJump(clock, 0xba62u);
        EquipmentClockBeginPreview(clock);
        break;
    default:
        return false;
    }
    return true;
}

static bool PrepareEquipmentCallClock(EquipmentCallClock *clock, uint32_t pc) {
    clock->span = (FixedSpanClock){
        .cpu = clock->call.cpu, .bank = 0x820000u, .timing = clock->timing
    };
    clock->next = pc;
    clock->returning = false;
    if (!EquipmentClockRegistersSupported(clock->call.cpu))
        return false;
    const bool planned = clock->entry == 0x82bd02u
        ? PrepareEquipmentScrollClock(clock, (uint16_t)pc)
        : PrepareEquipmentPickerClock(clock, (uint16_t)pc);
    return planned && EquipmentClockWindowSupported(clock);
}

static uint8_t EquipmentClockChild(void *context, Lufia2CpuState *state,
    uint32_t target, uint32_t site, uint8_t frame_size) {
    EquipmentCallClock *clock = context;
    assert(clock->span.index == clock->span.count && !clock->span.remaining);
    assert(clock->span.count &&
        clock->timing[clock->span.count - 1u].pc == (uint16_t)site);
    if (!Lufia2BridgePushedChild(&clock->call, state, target, site, frame_size))
        return 0u;
    const uint32_t landing = Lufia2BridgePushedReturnPc(site, frame_size);
    if (PrepareEquipmentCallClock(clock, landing))
        return 1u;
    clock->call.unwound = (RecompReturn)((int)interp_tier_dispatch_tail(
        clock->call.cpu, landing, landing,
        clock->call.frame.entry_s, clock->call.frame.hrv) + 1);
    return 0u;
}

static RecompReturn RunEquipmentCall(
    CpuState *cpu, uint32_t entry, uint32_t landing, EquipmentRoutine run) {
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    EquipmentCallClock clock = {0};
    clock.call = (ActorPushedCall){cpu, frame, RECOMP_RETURN_NORMAL};
    clock.entry = entry;
    if (!cpu->m_flag || cpu->host_return_valid != 2u ||
        !PrepareEquipmentCallClock(&clock, landing))
        return Lufia2BridgeFallback(cpu, &frame, landing);
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock.span, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    Lufia2ExecutionResult result;
    if (run)
        result = run(&memory, &state, EquipmentClockChild, &clock);
    else if (entry == 0x82bd02u)
        result = Lufia2MenuResumeEquipmentScrollDown(
            &memory, &state, landing, EquipmentClockChild, &clock);
    else
        result = Lufia2MenuResumeEquipmentChoice(
            &memory, &state, landing, EquipmentClockChild, &clock);
    if (result.flow == LUFIA2_EXECUTION_CHILD_UNWOUND)
        return (RecompReturn)((int)clock.call.unwound - 1);
    Lufia2BridgeStoreCpuState(cpu, &state);
    if (result.flow == LUFIA2_EXECUTION_BOUNDARY)
        return interp_tier_dispatch_tail(cpu, result.pc, result.pc, frame.entry_s, frame.hrv);
    BeginFixedSpanOpcode(&clock.span);
    assert(clock.returning && clock.next == result.pc &&
        clock.span.index == clock.span.count && !clock.span.remaining);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}

RecompReturn Lufia2TimedEquipmentChoice(CpuState *cpu) {
    return RunEquipmentCall(cpu, 0x82b907u, 0x82b907u, Lufia2MenuChooseEquipmentItem);
}

RecompReturn Lufia2TimedEquipmentScrollDown(CpuState *cpu) {
    return RunEquipmentCall(cpu, 0x82bd02u, 0x82bd02u, Lufia2MenuScrollEquipmentDown);
}

uint32_t Lufia2DecompEquipmentResumeReturn(CpuState *cpu, uint32_t landing) {
    const uint32_t owner = Lufia2EquipmentContinuationOwner(landing);
    if (!owner || !cpu->m_flag || !EquipmentClockRegistersSupported(cpu) ||
        !cpu_dispatch_has_entry(cpu, owner))
        return 0u;
    EquipmentCallClock clock = {0};
    clock.call.cpu = cpu;
    clock.entry = owner;
    if (!PrepareEquipmentCallClock(&clock, landing))
        return 0u;
    const uint16_t target = (uint16_t)((cpu->ram[cpu->S + 1u] |
        (uint16_t)cpu->ram[cpu->S + 2u] << 8) + 1u);
    return target >= 0x8000u ? 0x820000u | target : 0u;
}

RecompReturn Lufia2DecompEquipmentResume(CpuState *cpu, uint32_t landing) {
    cpu->host_return_valid = 2u;
    return RunEquipmentCall(cpu, Lufia2EquipmentContinuationOwner(landing), landing, NULL);
}
#else
uint32_t Lufia2DecompEquipmentResumeReturn(CpuState *cpu, uint32_t landing) {
    (void)cpu;
    (void)landing;
    return 0u;
}

RecompReturn Lufia2DecompEquipmentResume(CpuState *cpu, uint32_t landing) {
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    return Lufia2BridgeFallback(cpu, &frame, landing);
}
#endif

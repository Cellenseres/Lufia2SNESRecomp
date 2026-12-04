#include "field_diagnostic.h"
#include "lufia2/ancient_cave.h"
#include "lufia2/field.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_FIELD_DEVELOPER_CONTROLS_API) && defined(LUFIA2_CAVE_DIAGNOSTICS_API)
#include "bridge_call_frame.h"
#include "cpu_state_adapter.h"
#include "field_diagnostic_timing.h"
#include "native_opcode_window.h"
#include "runtime_timing.h"
#include "snes/snes.h"

extern Snes *g_snes;

typedef Lufia2ExecutionResult (*FieldDiagnosticFunction)(const Lufia2Memory *, Lufia2CpuState *);

typedef struct FieldDiagnosticEntry {
    uint32_t pc;
    FieldDiagnosticFunction run;
    uint8_t frame_size;
} FieldDiagnosticEntry;

static const FieldDiagnosticEntry diagnostic_entries[] = {
    [LUFIA2_FIELD_DIAGNOSTIC_SECOND_PAD_HIGH] = {0x8eb134u, Lufia2FieldConsumeSecondPadHigh, 2u},
    [LUFIA2_FIELD_DIAGNOSTIC_SECOND_PAD_LOW] = {0x8eb13bu, Lufia2FieldConsumeSecondPadLow, 2u},
    [LUFIA2_FIELD_DIAGNOSTIC_PRESSED_LOW] = {0x8eb142u, Lufia2FieldConsumePressedLow, 3u},
    [LUFIA2_FIELD_DIAGNOSTIC_PRESSED_HIGH] = {0x8eb149u, Lufia2FieldConsumePressedHigh, 3u},
    [LUFIA2_FIELD_DIAGNOSTIC_DRAW_VALUE] = {0x8eb23fu, Lufia2CaveDrawDiagnosticValue, 2u},
    [LUFIA2_FIELD_DIAGNOSTIC_DIVIDE_COORDINATE] = {0x8eb275u, Lufia2CaveDivideDiagnosticCoordinate, 2u},
    [LUFIA2_FIELD_DIAGNOSTIC_DRAW_MAP] = {0x8eb150u, Lufia2CaveDrawDiagnostics, 2u},
    [LUFIA2_FIELD_DIAGNOSTIC_DRAW_SPRITE_GRID] = {0x8584c6u, Lufia2FieldDrawDiagnosticSpriteGrid, 3u},
    [LUFIA2_FIELD_DIAGNOSTIC_DEVELOPER_CONTROLS] = {0x8eb0d4u, NULL, 3u},
};

typedef struct FieldDiagnosticClock {
    FixedSpanClock span;
    Lufia2FieldDiagnosticOperation operation;
    unsigned phase;
    unsigned cell;
    unsigned link;
    bool narrow;
    bool controller;
    bool waiting;
    ActorPushedCall call;
} FieldDiagnosticClock;

static void SelectDiagnosticPhase(FieldDiagnosticClock *clock, FieldDiagnosticPhase phase) {
    Lufia2SelectFieldDiagnosticPhase(&clock->span, phase);
}

static unsigned DiagnosticInputPath(const CpuState *cpu, unsigned held, unsigned mask) {
    if (!(cpu->ram[held] & mask))
        return 0u;
    return cpu->ram[held + 4u] & mask ? 2u : 1u;
}

static FieldDiagnosticPhase InputPhase(unsigned path, FieldDiagnosticPhase empty,
                                      FieldDiagnosticPhase held, FieldDiagnosticPhase pressed) {
    const FieldDiagnosticPhase phases[] = {empty, held, pressed};
    return phases[path];
}

static void SelectDiagnosticController(FieldDiagnosticClock *clock) {
    const CpuState *cpu = clock->span.cpu;
    if (clock->waiting) {
        clock->span.count = 0u;
        return;
    }
    unsigned path;
    switch (clock->phase++) {
    case 0u:
        path = DiagnosticInputPath(cpu, 0x49u, 0x20u);
        SelectDiagnosticPhase(clock, InputPhase(path, FIELD_DIAGNOSTIC_PHASE_CONTROL_0_0,
            FIELD_DIAGNOSTIC_PHASE_CONTROL_0_1, FIELD_DIAGNOSTIC_PHASE_CONTROL_0_2));
        clock->waiting = path == 2u;
        break;
    case 1u:
        if (cpu->ram[(cpu->DB == 0x7fu ? 0x10000u : 0u) + 0x57cu]) {
            SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_CONTROL_1_1);
        } else {
            SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_CONTROL_1_0);
            clock->phase = 8u;
        }
        break;
    case 2u:
        path = DiagnosticInputPath(cpu, 0x47u, 0x10u);
        SelectDiagnosticPhase(clock, InputPhase(path, FIELD_DIAGNOSTIC_PHASE_CONTROL_2_0,
            FIELD_DIAGNOSTIC_PHASE_CONTROL_2_1, FIELD_DIAGNOSTIC_PHASE_CONTROL_2_2));
        clock->waiting = path == 2u;
        if (!clock->waiting) clock->phase = 4u;
        break;
    case 3u:
        SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_CONTROL_3_0);
        clock->waiting = true;
        break;
    case 4u:
        path = DiagnosticInputPath(cpu, 0x49u, 0x40u);
        SelectDiagnosticPhase(clock, InputPhase(path, FIELD_DIAGNOSTIC_PHASE_CONTROL_4_0,
            FIELD_DIAGNOSTIC_PHASE_CONTROL_4_1, FIELD_DIAGNOSTIC_PHASE_CONTROL_4_2));
        clock->waiting = path == 2u;
        break;
    case 5u:
        path = DiagnosticInputPath(cpu, 0x49u, 0x80u);
        SelectDiagnosticPhase(clock, InputPhase(path, FIELD_DIAGNOSTIC_PHASE_CONTROL_5_0,
            FIELD_DIAGNOSTIC_PHASE_CONTROL_5_1, FIELD_DIAGNOSTIC_PHASE_CONTROL_5_2));
        clock->waiting = path == 2u;
        break;
    case 6u:
        path = DiagnosticInputPath(cpu, 0x48u, 0x80u);
        SelectDiagnosticPhase(clock, InputPhase(path, FIELD_DIAGNOSTIC_PHASE_CONTROL_6_0,
            FIELD_DIAGNOSTIC_PHASE_CONTROL_6_1, FIELD_DIAGNOSTIC_PHASE_CONTROL_6_2));
        break;
    case 7u:
        if (cpu->ram[0x1e75au]) {
            SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_CONTROL_7_1);
            clock->phase = 11u;
        } else {
            SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_CONTROL_7_0);
        }
        break;
    case 8u:
        SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_CONTROL_8_0);
        clock->phase = 10u;
        break;
    case 9u:
        SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_CONTROL_MAP_RETURN);
        clock->phase = 8u;
        break;
    case 11u:
        clock->operation = LUFIA2_FIELD_DIAGNOSTIC_DRAW_MAP;
        clock->phase = clock->cell = clock->link = 0u;
        SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_MAP_SETUP);
        break;
    default:
        clock->span.count = 0u;
        break;
    }
}

static void NextDiagnosticSpan(FieldDiagnosticClock *clock) {
    if (clock->operation == LUFIA2_FIELD_DIAGNOSTIC_DEVELOPER_CONTROLS) {
        SelectDiagnosticController(clock);
    } else if (clock->operation == LUFIA2_FIELD_DIAGNOSTIC_DRAW_MAP) {
        if (clock->phase == 0u) {
            const bool clear = clock->span.cpu->ram[0x1ea00u + clock->cell] == 0u;
            if (clock->cell == 255u) {
                if (clear) SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_MAP_CELL_CLEAR_LAST);
                else SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_MAP_CELL_GLYPH_LAST);
                clock->phase = 1u;
            } else if ((clock->cell & 15u) == 15u) {
                if (clear) SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_MAP_CELL_CLEAR_ROW);
                else SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_MAP_CELL_GLYPH_ROW);
            } else {
                if (clear) SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_MAP_CELL_CLEAR_NEXT);
                else SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_MAP_CELL_GLYPH_NEXT);
            }
            ++clock->cell;
        } else if (clock->phase == 1u) {
            SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_MAP_VALUES);
            clock->phase = 2u;
        } else if (clock->phase == 2u) {
            if (clock->span.cpu->ram[0x1e6f1u + clock->link] == 0xffu) {
                if (clock->link < 15u) SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_MAP_LINK_STOP_PAGE);
                else SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_MAP_LINK_STOP_CROSS);
                clock->phase = 3u;
            } else if (clock->link == 63u) {
                SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_MAP_LINK_LAST_CROSS);
                clock->phase = 3u;
            } else if (clock->link < 15u) {
                SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_MAP_LINK_NEXT_PAGE);
            } else {
                SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_MAP_LINK_NEXT_CROSS);
            }
            ++clock->link;
        } else if (clock->phase == 3u) {
            SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_MAP_FINISH);
            clock->phase = 4u;
        } else if (clock->controller) {
            clock->operation = LUFIA2_FIELD_DIAGNOSTIC_DEVELOPER_CONTROLS;
            clock->phase = 9u;
            SelectDiagnosticController(clock);
        } else {
            clock->span.count = 0u;
        }
    } else if (clock->operation == LUFIA2_FIELD_DIAGNOSTIC_DRAW_SPRITE_GRID) {
        if (clock->cell < 64u) {
            if (++clock->cell == 64u) SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_SPRITE_CELL_LAST_CROSS);
            else SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_SPRITE_CELL_NEXT_CROSS);
        } else if (!clock->phase++) {
            if (clock->narrow) SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_SPRITE_FINISH_1);
            else SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_SPRITE_FINISH_0);
        } else {
            clock->span.count = 0u;
        }
    } else {
        clock->span.count = 0u;
    }
}

static void AdvanceDiagnosticClock(FieldDiagnosticClock *clock) {
    for (;;) {
        BeginFixedSpanOpcode(&clock->span);
        if (clock->span.remaining || !clock->span.count)
            return;
        assert(clock->span.index == clock->span.count);
        NextDiagnosticSpan(clock);
    }
}

static uint8_t FieldDiagnosticRead(void *context, uint32_t address) {
    FieldDiagnosticClock *clock = context;
    AdvanceDiagnosticClock(clock);
    return FixedSpanRead(&clock->span, address);
}

static void FieldDiagnosticWrite(void *context, uint32_t address, uint8_t value) {
    FieldDiagnosticClock *clock = context;
    AdvanceDiagnosticClock(clock);
    FixedSpanWrite(&clock->span, address, value);
}

static bool FieldDiagnosticWindow(const CpuState *cpu, uint32_t entry, Lufia2FieldDiagnosticOperation operation) {
    unsigned budget = 2048u;
    if (operation == LUFIA2_FIELD_DIAGNOSTIC_DRAW_MAP ||
        operation == LUFIA2_FIELD_DIAGNOSTIC_DEVELOPER_CONTROLS)
        budget = 180000u;
    else if (operation == LUFIA2_FIELD_DIAGNOSTIC_DRAW_SPRITE_GRID)
        budget = 64000u;
    if (operation == LUFIA2_FIELD_DIAGNOSTIC_DEVELOPER_CONTROLS && cpu->ram && (cpu->DB == 0x7eu || (cpu->DB & 0x7fu) < 0x40u) &&
        !cpu->ram[0x57cu] && !(cpu->ram[0x49u] & cpu->ram[0x4du] & 0x20u))
        budget = 2048u;
    const unsigned frame = diagnostic_entries[operation].frame_size;
    if (cpu->D || cpu->_flag_D || cpu->S < 0x1f20u ||
        cpu->host_return_valid != frame ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - budget ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1ffcu, false, 1363u, budget) ||
        !(cpu->DB == 0x7eu || cpu->DB == 0x7fu || (cpu->DB & 0x7fu) < 0x40u) ||
        !Lufia2DecompFrameRangeQuiet(0x8eb0d4u, 0x8eb1d4u) ||
        !Lufia2DecompFrameRangeQuiet(0x8eb1d4u, 0x8eb288u) ||
        !Lufia2DecompFrameRangeQuiet(0x8584c6u, 0x85850eu))
        return false;
    const unsigned line = g_snes->vPos;
    if (line < 225u) {
        if (!g_snes->hdmaBeamOff || (225u - line) * 1364u - g_snes->hPos <= budget)
            return false;
    } else if (line >= 262u || (262u - line) * 1364u - g_snes->hPos <= budget) {
        return false;
    }
    return Lufia2RuntimeRefreshAligned(cpu);
}

static bool PrepareFieldDiagnostic(FieldDiagnosticClock *clock, CpuState *cpu,
    uint32_t entry, Lufia2FieldDiagnosticOperation operation) {
    if (!FieldDiagnosticWindow(cpu, entry, operation))
        return false;
    *clock = (FieldDiagnosticClock){0};
    clock->span.cpu = cpu;
    clock->span.bank = entry & 0xff0000u;
    clock->operation = operation;
    clock->narrow = cpu->x_flag != 0u;
    switch (operation) {
    case LUFIA2_FIELD_DIAGNOSTIC_SECOND_PAD_HIGH:
        if (cpu->A & cpu->ram[0x49u] & 0xffu) SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_INPUT_0_HELD);
        else SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_INPUT_0_EMPTY);
        break;
    case LUFIA2_FIELD_DIAGNOSTIC_SECOND_PAD_LOW:
        if (cpu->A & cpu->ram[0x48u] & 0xffu) SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_INPUT_1_HELD);
        else SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_INPUT_1_EMPTY);
        break;
    case LUFIA2_FIELD_DIAGNOSTIC_PRESSED_LOW:
        if (cpu->A & cpu->ram[0x46u] & 0xffu) SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_INPUT_2_HELD);
        else SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_INPUT_2_EMPTY);
        break;
    case LUFIA2_FIELD_DIAGNOSTIC_PRESSED_HIGH:
        if (cpu->A & cpu->ram[0x47u] & 0xffu) SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_INPUT_3_HELD);
        else SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_INPUT_3_EMPTY);
        break;
    case LUFIA2_FIELD_DIAGNOSTIC_DRAW_VALUE: SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_VALUE); break;
    case LUFIA2_FIELD_DIAGNOSTIC_DIVIDE_COORDINATE: SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_DIVIDE); break;
    case LUFIA2_FIELD_DIAGNOSTIC_DRAW_MAP: SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_MAP_SETUP); break;
    case LUFIA2_FIELD_DIAGNOSTIC_DRAW_SPRITE_GRID:
        if (clock->narrow) SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_SPRITE_SETUP_1);
        else SelectDiagnosticPhase(clock, FIELD_DIAGNOSTIC_PHASE_SPRITE_SETUP_0);
        break;
    case LUFIA2_FIELD_DIAGNOSTIC_DEVELOPER_CONTROLS:
        clock->controller = true;
        SelectDiagnosticController(clock);
        break;
    default: return false;
    }
    return true;
}

static RecompReturn RunFieldDiagnostic(CpuState *cpu, uint32_t entry,
    Lufia2FieldDiagnosticOperation operation, const FieldDiagnosticEntry *diagnostic) {
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    FieldDiagnosticClock clock;
    if (!PrepareFieldDiagnostic(&clock, cpu, entry, operation))
        return Lufia2BridgeFallback(cpu, &frame, entry);
    const Lufia2Memory memory = {FieldDiagnosticRead, FieldDiagnosticWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = diagnostic->run(&memory, &state);
    AdvanceDiagnosticClock(&clock);
    assert(!clock.span.count && !clock.span.remaining && result.flow == LUFIA2_EXECUTION_RETURNED);
    Lufia2BridgeStoreCpuState(cpu, &state);
    if (diagnostic->frame_size == 3u)
        return Lufia2BridgeReturnTimedLongCall(cpu, &frame, result.pc);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}

static uint8_t FieldDiagnosticChild(void *context, Lufia2CpuState *state,
    uint32_t target, uint32_t site, uint8_t frame_size) {
    FieldDiagnosticClock *clock = context;
    AdvanceDiagnosticClock(clock);
    assert(clock->waiting && !clock->span.count && !clock->span.remaining);
    if (!Lufia2BridgePushedChild(&clock->call, state, target, site, frame_size))
        return 0u;
    const uint32_t landing = Lufia2BridgePushedReturnPc(site, frame_size);
    if (FieldDiagnosticWindow(clock->call.cpu, landing, LUFIA2_FIELD_DIAGNOSTIC_DEVELOPER_CONTROLS)) {
        clock->waiting = false;
        SelectDiagnosticController(clock);
        return 1u;
    }
    clock->call.unwound = (RecompReturn)((int)interp_tier_dispatch_tail(
        clock->call.cpu, landing, landing, clock->call.frame.entry_s,
        clock->call.frame.hrv) + 1);
    return 0u;
}

static RecompReturn RunDeveloperControls(CpuState *cpu) {
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    FieldDiagnosticClock clock;
    if (!PrepareFieldDiagnostic(&clock, cpu, 0x8eb0d4u, LUFIA2_FIELD_DIAGNOSTIC_DEVELOPER_CONTROLS))
        return Lufia2BridgeFallback(cpu, &frame, 0x8eb0d4u);
    clock.call = (ActorPushedCall){cpu, frame, RECOMP_RETURN_NORMAL};
    const Lufia2Memory memory = {FieldDiagnosticRead, FieldDiagnosticWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2FieldRunDeveloperControls(
        &memory, &state, FieldDiagnosticChild, &clock);
    if (result.flow == LUFIA2_EXECUTION_CHILD_UNWOUND)
        return (RecompReturn)((int)clock.call.unwound - 1);
    AdvanceDiagnosticClock(&clock);
    Lufia2BridgeStoreCpuState(cpu, &state);
    assert(!clock.span.count && !clock.span.remaining);
    if (result.flow == LUFIA2_EXECUTION_BOUNDARY)
        return interp_tier_dispatch_tail(cpu, result.pc, result.pc, frame.entry_s, frame.hrv);
    return Lufia2BridgeReturnTimedLongCall(cpu, &frame, result.pc);
}

RecompReturn Lufia2TimedFieldDiagnostic(CpuState *cpu, Lufia2FieldDiagnosticOperation operation) {
    assert((unsigned)operation < sizeof diagnostic_entries / sizeof *diagnostic_entries);
    if (operation == LUFIA2_FIELD_DIAGNOSTIC_DEVELOPER_CONTROLS)
        return RunDeveloperControls(cpu);
    const FieldDiagnosticEntry *diagnostic = &diagnostic_entries[operation];
    return RunFieldDiagnostic(cpu, diagnostic->pc, operation, diagnostic);
}

#endif

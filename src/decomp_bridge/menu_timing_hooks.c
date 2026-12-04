#include "menu_timing_hooks.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "frame_wait_hooks.h"
#include "native_opcode_window.h"
#include "runtime_timing.h"
#include "snes/snes.h"

#if defined(LUFIA2_HAVE_NATIVE_SELECT_RESUMPTIONS)
#include "select_resume_timing.h"
#endif

extern Snes *g_snes;

#if defined(LUFIA2_HAVE_NATIVE_MENU_RECTANGLE_STEPS)
#include "lufia2/menu_rectangle.h"
#endif
#if defined(LUFIA2_HAVE_NATIVE_MENU_CURSOR_POLL)
#include "lufia2/menu_input_phase.h"
#endif

#if defined(LUFIA2_HAVE_NATIVE_SELECT_RESUMPTIONS)
typedef struct SelectResumeBus {
    CpuState *cpu;
    unsigned progress_mask;
} SelectResumeBus;

static uint8_t SelectResumeRead(void *context, uint32_t address) {
    SelectResumeBus *bus = context;
    bool progress = false;
    const uint8_t value = Lufia2DecompFrameReturnReadByte(bus->cpu, address, &progress);
    if (progress)
        bus->progress_mask |= 1u;
    return value;
}

static void SelectResumeWrite(void *context, uint32_t address, uint8_t value) {
    SelectResumeBus *bus = context;
    bool progress = false;
    Lufia2DecompFrameReturnWriteByte(bus->cpu, address, value, &progress);
    if (progress)
        bus->progress_mask |= 1u << 3u;
}

void Lufia2SelectResumeHook(CpuState *cpu, uint32_t entry) {
    if (!Lufia2FrameReturnWindowSupported(cpu, entry))
        return;
    SelectResumeBus bus = {cpu, 0u};
    const Lufia2Memory memory = {SelectResumeRead, SelectResumeWrite, &bus, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2SelectScreenStepResumption(&memory, &state, entry);
    if (result.flow != LUFIA2_EXECUTION_BOUNDARY || result.pc == entry)
        return;
    const Lufia2SelectResumeSchedule schedule = Lufia2SelectResumeScheduleFor(entry, result.pc);
    const unsigned fetch_speed = cpu_region_speed(entry);
    Lufia2BridgeStoreCpuState(cpu, &state);
    for (unsigned step = 0; step < schedule.count; ++step) {
        const Lufia2SelectResumeOpcode opcode = schedule.opcodes[step];
        Lufia2DecompFrameReturnAccountOpcode(cpu, opcode.cycles,
                                             Lufia2SelectResumeMasterClocks(opcode, fetch_speed),
                                             (bus.progress_mask & (1u << step)) != 0u);
    }
    Lufia2DecompFrameReturnComplete(schedule.count, bus.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
bool Lufia2DecompSelectResumeHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return (pc == 0x868333u || pc == 0x868352u || pc == 0x8682fcu) &&
           hook == Lufia2SelectResumeHook;
}

#endif

#if defined(LUFIA2_HAVE_NATIVE_MENU_CURSOR_POLL)
static const Lufia2TimedOpcode cursor_poll_opcodes[] = {
    {0x8b0cu, 3u, 5u, 0u, 0u, 0u}, {0x8b0fu, 1u, 2u, 0u, 0u, 0u}, {0x8b10u, 1u, 2u, 0u, 0u, 0u},
    {0x8b11u, 1u, 2u, 0u, 0u, 0u}, {0x8b12u, 1u, 2u, 0u, 0u, 0u}, {0x8b13u, 1u, 2u, 0u, 0u, 0u},
    {0x8b14u, 3u, 4u, 0u, 0u, 0u}, {0x8b17u, 2u, 2u, 0u, 0u, 0u}, {0x8b19u, 3u, 6u, 0u, 0u, 0u}};

static void ActorBridgeCursorPollCheckpoint(void *context, Lufia2CpuState *state, uint32_t pc) {
    Lufia2TimedBus *bus = context;
    Lufia2TimedBusFinish(bus, pc);
    Lufia2BridgeStoreCpuState(bus->cpu, state);
    const Lufia2TimedOpcode *opcode = NULL;
    for (unsigned i = 0; i < sizeof cursor_poll_opcodes / sizeof cursor_poll_opcodes[0]; ++i)
        if (cursor_poll_opcodes[i].pc == (uint16_t)pc) {
            opcode = cursor_poll_opcodes + i;
            break;
        }
    if (!opcode)
        return;
    bus->opcode = opcode;
    bus->word_start = pc == 0x828b0cu ? opcode->fetched : 0u;
    bus->word_bank_wrap = false;
    bus->master = 0u;
    bus->transfers = 0u;
    bus->progress = false;
    bus->cycles = opcode->cycles + (pc == 0x828b14u && state->x >= 0x3fu);
    for (unsigned i = 0; i < opcode->fetched; ++i)
        (void)Lufia2TimedBusRead(bus, pc + i);
}

void Lufia2PrepareCursorPollHook(CpuState *cpu, uint32_t entry) {
    if (entry != 0x828b0cu || cpu->m_flag != 1u || cpu->x_flag ||
        !(cpu->DB < 0x40u || cpu->DB == 0x7eu || (cpu->DB >= 0x80u && cpu->DB < 0xc0u)) ||
        !Lufia2RuntimeTimingWindowSupported(
            cpu, entry, 0x1fffu, 28u * LUFIA2_MAX_BUS_ACCESS_CLOCKS + LUFIA2_WRAM_REFRESH_CLOCKS))
        return;
    const uint16_t cursor = cpu->ram[0x14a9u] | (uint16_t)cpu->ram[0x14aau] << 8;
    if ((uint16_t)(cursor - 5u) > 0xffu)
        return;
    Lufia2TimedBus bus = {0};
    bus.cpu = cpu;
    const Lufia2Memory memory = {Lufia2TimedBusRead, Lufia2TimedBusWrite, &bus,
                                 ActorBridgeCursorPollCheckpoint, &bus};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2MenuPrepareCursorPoll(&memory, &state);
    Lufia2TimedBusFinish(&bus, result.pc);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(bus.count, bus.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
bool Lufia2DecompCursorPollHookOwned(uint32_t pc, void (*hook)(CpuState *, uint32_t)) {
    return pc == 0x828b0cu && hook == Lufia2PrepareCursorPollHook;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_MENU_RECTANGLE_STEPS)
typedef struct ActorMenuRectangleOpcode {
    Lufia2TimedOpcode timing;
    uint8_t accumulator_8;
} ActorMenuRectangleOpcode;

static const ActorMenuRectangleOpcode menu_rectangle_opcodes[] = {
    {{0x83b5u, 2u, 4u, 0u, 0u, 0u}, 0u}, {{0x83b7u, 2u, 4u, 0u, 0u, 0u}, 0u},
    {{0x83b9u, 2u, 4u, 0u, 0u, 0u}, 0u}, {{0x83bbu, 1u, 2u, 0u, 0u, 0u}, 0u},
    {{0x83bcu, 2u, 3u, 0u, 0u, 0u}, 0u}, {{0x83beu, 2u, 3u, 0u, 0u, 0u}, 1u},
    {{0x83c0u, 1u, 3u, 0u, 0u, 0u}, 1u}, {{0x83c1u, 2u, 3u, 0u, 0u, 0u}, 1u},
    {{0x83c3u, 2u, 3u, 0u, 0u, 0u}, 1u}, {{0x83c5u, 1u, 3u, 0u, 0u, 0u}, 0u},
    {{0x83c6u, 2u, 3u, 0u, 0u, 0u}, 0u}, {{0x83c8u, 2u, 2u, 0u, 0u, 0u}, 1u},
    {{0x83cau, 1u, 3u, 0u, 0u, 0u}, 1u}, {{0x83cbu, 1u, 4u, 0u, 0u, 0u}, 1u},
    {{0x83ccu, 2u, 3u, 0u, 0u, 0u}, 1u}, {{0x83ceu, 2u, 4u, 0u, 0u, 0u}, 0u},
    {{0x83d0u, 2u, 4u, 0u, 0u, 0u}, 0u}, {{0x83d2u, 3u, 7u, 0u, 0u, 0u}, 0u},
    {{0x83d5u, 3u, 7u, 0u, 0u, 0u}, 0u}, {{0x83d8u, 1u, 2u, 0u, 0u, 0u}, 0u},
    {{0x83d9u, 1u, 2u, 0u, 0u, 0u}, 0u}, {{0x83dau, 1u, 2u, 0u, 0u, 0u}, 0u},
    {{0x83dbu, 2u, 2u, 0u, 0u, 1u}, 0u}, {{0x83ddu, 2u, 4u, 0u, 0u, 0u}, 0u},
    {{0x83dfu, 1u, 2u, 0u, 0u, 0u}, 0u}, {{0x83e0u, 3u, 3u, 0u, 0u, 0u}, 0u},
    {{0x83e3u, 2u, 4u, 0u, 0u, 0u}, 0u}, {{0x83e5u, 2u, 7u, 0u, 0u, 0u}, 0u},
    {{0x83e7u, 2u, 2u, 0u, 0u, 1u}, 0u}, {{0x83e9u, 1u, 4u, 0u, 0u, 0u}, 0u},
};

const unsigned lufia2_menu_rectangle_hook_count =
    sizeof menu_rectangle_opcodes / sizeof menu_rectangle_opcodes[0];

uint32_t Lufia2MenuRectangleHookEntry(unsigned index) {
    return 0x820000u | menu_rectangle_opcodes[index].timing.pc;
}

#if defined(LUFIA2_HAVE_NATIVE_MENU_RECTANGLE_SPANS)
void Lufia2MenuRectangleStepHook(CpuState *cpu, uint32_t entry);

static unsigned RectangleColumnSpanSize(CpuState *cpu, uint32_t entry) {
    if (entry != 0x8283d2u || cpu->PB != 0x82u || cpu->DB != 0x7eu || cpu->m_flag || cpu->x_flag ||
        cpu->D || cpu->_flag_D || !cpu->ram || !cpu->Y || cpu->Y > 32u || (cpu->X & 1u) ||
        (unsigned)cpu->X + 2u * cpu->Y > 0x800u ||
        (cpu->host_return_valid != 0u && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u) ||
        !Lufia2DecompFrameReturnCpuReady() || !g_snes || g_snes->ram != cpu->ram ||
        g_snes->vPos >= 262u || cpu->coprocessor_master_cycles != cpu->master_cycles ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1fffu, true, 1363u, 1u))
        return 0u;
    const unsigned opcodes =
        Lufia2DecompFrameOwnedSpanBudget(entry, 0x8283ddu, Lufia2MenuRectangleStepHook);
    unsigned limit = opcodes / 6u;
    if (limit > cpu->Y)
        limit = cpu->Y;
    if (limit > LUFIA2_MENU_RECTANGLE_SPAN_MAX_COLUMNS)
        limit = LUFIA2_MENU_RECTANGLE_SPAN_MAX_COLUMNS;
    if (!limit)
        return 0u;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return 0u;
    const unsigned fence =
        !g_snes->hdmaBeamOff && g_snes->vPos < 225u && g_snes->hPos < 1024u ? 1024u : 1364u;
    uint64_t room = fence - g_snes->hPos - 1u;
    const uint64_t deadline = Lufia2DecompFrameReturnDeadline();
    if (deadline <= cpu->master_cycles)
        return 0u;
    if (room > deadline - cpu->master_cycles)
        room = deadline - cpu->master_cycles;
    if (room > UINT64_MAX - cpu->master_cycles)
        room = UINT64_MAX - cpu->master_cycles;
    const unsigned column_clocks = 11u * cpu_region_speed(entry) + 80u;
    unsigned columns = 0u;
    for (unsigned count = 1u; count <= limit; ++count) {
        const unsigned raw = count * column_clocks - (count == cpu->Y ? 6u : 0u);
        const uint64_t refresh = charged ? (phase + raw) / 1364u * 40u : 40u * (raw / 1364u + 1u);
        if (raw + refresh > room)
            break;
        columns = count;
    }
    return columns;
}

static bool RunRectangleColumnSpan(CpuState *cpu, uint32_t entry) {
    const unsigned columns = RectangleColumnSpanSize(cpu, entry);
    if (!columns)
        return false;
    FixedSpanOpcode timing[6u * LUFIA2_MENU_RECTANGLE_SPAN_MAX_COLUMNS];
    for (unsigned column = 0u; column < columns; ++column) {
        FixedSpanOpcode *cell = timing + 6u * column;
        cell[0] = (FixedSpanOpcode){0x83d2u, 3u, 7u, 2u};
        cell[1] = (FixedSpanOpcode){0x83d5u, 3u, 7u, 2u};
        cell[2] = (FixedSpanOpcode){0x83d8u, 1u, 2u, 0u};
        cell[3] = (FixedSpanOpcode){0x83d9u, 1u, 2u, 0u};
        cell[4] = (FixedSpanOpcode){0x83dau, 1u, 2u, 0u};
        cell[5] = (FixedSpanOpcode){0x83dbu, 2u, (uint8_t)(column + 1u == cpu->Y ? 2u : 3u), 0u};
    }
    FixedSpanClock clock = {0};
    clock.cpu = cpu;
    clock.bank = 0x820000u;
    clock.timing = timing;
    clock.count = 6u * columns;
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result =
        Lufia2MenuClearLayerRectangleColumns(&memory, &state, columns);
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == clock.count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    /* Every WRAM write advances the bridge epoch. */
    Lufia2DecompFrameReturnCompleteSpan(clock.count, clock.count - 4u);
    interp_bridge_pre_opcode_redirect(result.pc);
    return true;
}
#endif

void Lufia2MenuRectangleStepHook(CpuState *cpu, uint32_t entry) {
#if defined(LUFIA2_HAVE_NATIVE_MENU_RECTANGLE_SPANS)
    if (entry == 0x8283d2u && RunRectangleColumnSpan(cpu, entry))
        return;
#endif
    const ActorMenuRectangleOpcode *selected = NULL;
    for (unsigned i = 0; i < sizeof menu_rectangle_opcodes / sizeof menu_rectangle_opcodes[0]; ++i)
        if ((0x820000u | menu_rectangle_opcodes[i].timing.pc) == entry) {
            selected = menu_rectangle_opcodes + i;
            break;
        }
    if (!selected || cpu->m_flag != selected->accumulator_8 || cpu->x_flag || cpu->D ||
        cpu->_flag_D || !g_snes || !g_snes->hdmaBeamOff ||
        cpu->coprocessor_master_cycles != cpu->master_cycles)
        return;
    if ((entry == 0x8283d2u || entry == 0x8283d5u) &&
        (cpu->DB != 0x7eu || cpu->X >= 0x0800u || (cpu->X & 1u)))
        return;
    const Lufia2TimedOpcode *opcode = &selected->timing;
    const unsigned budget = (opcode->cycles + opcode->branch) * LUFIA2_MAX_BUS_ACCESS_CLOCKS +
                            LUFIA2_WRAM_REFRESH_CLOCKS;
    if (!Lufia2RuntimeSingleOpcodeSupported(cpu, entry, budget, false))
        return;
    Lufia2TimedBus bus = {0};
    bus.cpu = cpu;
    bus.opcode = opcode;
    bus.cycles = opcode->cycles;
    if (entry == 0x8283ceu || entry == 0x8283d0u || entry == 0x8283ddu || entry == 0x8283e5u)
        bus.word_start = opcode->fetched;
    bus.word_bank_wrap = true;
    for (unsigned i = 0; i < opcode->fetched; ++i)
        (void)Lufia2TimedBusRead(&bus, entry + i);
    const Lufia2Memory memory = {Lufia2TimedBusRead, Lufia2TimedBusWrite, &bus, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2MenuClearLayerRectangleStep(&memory, &state, entry);
    Lufia2TimedBusFinish(&bus, result.pc);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(1u, bus.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

bool Lufia2DecompMenuRectangleHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
#if defined(LUFIA2_HAVE_NATIVE_MENU_RECTANGLE_STEPS)
    return pc >= 0x8283b5u && pc <= 0x8283e9u && hook == Lufia2MenuRectangleStepHook;
#else
    (void)pc;
    (void)hook;
    return false;
#endif
}
#endif

#include "frame_wait_hooks.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#include "boot_nmi_wait.h"
#include "bridge_call_frame.h"
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "frame_return_timing.h"
#include "lufia2/field.h"
#include "lufia2/frame_wait.h"
#include "native_opcode_window.h"
#include "native_wait.h"
#include "runtime_timing.h"
#include "snes/snes.h"

extern Snes *g_snes;

bool Lufia2FrameReturnWindowSupported(const CpuState *cpu, uint32_t entry) {
    unsigned stack_limit = 0x1ff8u;
#if defined(LUFIA2_HAVE_NATIVE_SELECT_RESUMPTIONS)
    const bool selection = entry == 0x868333u || entry == 0x868352u || entry == 0x8682fcu;
    if (selection && (cpu->DB != 0x7eu || cpu->D || cpu->_flag_D || cpu->x_flag))
        return false;
#else
    const bool selection = false;
#endif
    if (entry != 0x8293ccu && entry != 0x868b52u && entry != 0x869756u && entry != 0x868b6fu &&
        !selection)
        return false;
    if (entry == 0x868b6fu) {
        stack_limit = 0x1ff7u;
        if (cpu->x_flag)
            return false;
    }
    return Lufia2BridgeTimedStepWindowSupported(cpu, entry, stack_limit, entry == 0x869756u, 800u,
                                                256u);
}

typedef struct ActorBridgeFrameReturnBus {
    CpuState *cpu;
    Lufia2FrameReturnSchedule schedule;
    unsigned opcode;
    unsigned pulled;
    unsigned progress_mask;
} ActorBridgeFrameReturnBus;

static uint8_t ActorBridgeFrameReturnRead(void *context, uint32_t address) {
    ActorBridgeFrameReturnBus *bus = context;
    bool progress = false;
    const uint8_t value = Lufia2DecompFrameReturnReadByte(bus->cpu, address, &progress);
    if (progress)
        bus->progress_mask |= 1u << bus->opcode;
    if (++bus->pulled == bus->schedule.pulled_bytes[bus->opcode]) {
        bus->pulled = 0u;
        ++bus->opcode;
    }
    return value;
}

void Lufia2FrameReturnHook(CpuState *cpu, uint32_t entry) {
    if (!Lufia2FrameReturnWindowSupported(cpu, entry))
        return;
    const Lufia2FrameReturnSchedule schedule =
        Lufia2FrameReturnScheduleFor(entry, cpu->ram[cpu->S + 1u], cpu->m_flag);
    const unsigned fetch_speed = cpu_region_speed(entry);
    ActorBridgeFrameReturnBus bus = {cpu, schedule, 0u, 0u, 0u};
    const Lufia2Memory memory = {ActorBridgeFrameReturnRead, NULL, &bus, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result =
        entry == 0x868b6fu ? Lufia2SpriteFrameRestoreRegisters(&memory, &state)
                           : Lufia2FrameWaitRestoreRegisters(&memory, &state, entry);
    if (result.flow != LUFIA2_EXECUTION_BOUNDARY || result.pc == entry)
        return;
    Lufia2BridgeStoreCpuState(cpu, &state);
    cpu->PB = state.program_bank;
    for (unsigned step = 0; step < schedule.count; ++step)
        Lufia2DecompFrameReturnAccountOpcode(
            cpu, Lufia2FrameReturnCpuCycles(schedule.pulled_bytes[step]),
            Lufia2FrameReturnMasterClocks(schedule.pulled_bytes[step], fetch_speed),
            (bus.progress_mask & (1u << step)) != 0u);
    Lufia2DecompFrameReturnComplete(schedule.count, bus.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}

bool Lufia2DecompFrameRestoreHookOwned(uint32_t pc, void (*hook)(CpuState *, uint32_t)) {
    return (pc == 0x8293ccu || pc == 0x868b52u || pc == 0x868b6fu || pc == 0x869756u) &&
           hook == Lufia2FrameReturnHook;
}

#if defined(LUFIA2_HAVE_NATIVE_SOUND_POLL_RUNS) || defined(LUFIA2_HAVE_NATIVE_FRAME_POLL_RUNS)
#if defined(LUFIA2_FIELD_TRANSITION_POLL_API)
void Lufia2TransitionPollHook(CpuState *cpu, uint32_t entry);

#if defined(LUFIA2_HAVE_NATIVE_SCENE_WAITS)
bool Lufia2DecompMapTransitionPollHookOwned(uint32_t pc, void (*hook)(CpuState *, uint32_t)) {
    return pc == 0x8385afu && hook == Lufia2TransitionPollHook;
}

static const uint32_t scene_wait_pcs[] = {0x8eb2bdu, 0x8eb2c0u, 0x8eb2e6u, 0x8eb2e9u};

const unsigned lufia2_scene_wait_hook_count = sizeof scene_wait_pcs / sizeof scene_wait_pcs[0];

uint32_t Lufia2SceneWaitHookEntry(unsigned index) { return scene_wait_pcs[index]; }

void Lufia2SceneWaitHook(CpuState *cpu, uint32_t pc) {
    if (!Lufia2NativeWaitTryHook(cpu, pc) && (pc == 0x8eb2bdu || pc == 0x8eb2e6u))
        Lufia2TransitionPollHook(cpu, pc);
}

bool Lufia2NativeSceneWaitHookOwned(uint32_t pc, void (*hook)(CpuState *, uint32_t)) {
    if (hook != Lufia2SceneWaitHook)
        return false;
    for (unsigned i = 0u; i < sizeof scene_wait_pcs / sizeof scene_wait_pcs[0]; ++i)
        if (scene_wait_pcs[i] == pc)
            return true;
    return false;
}
#endif

bool Lufia2TransitionPollHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
#if defined(LUFIA2_HAVE_NATIVE_SCENE_WAITS)
    if (Lufia2NativeSceneWaitHookOwned(pc, hook))
        return true;
#endif
    return hook == Lufia2TransitionPollHook &&
           (pc == 0x8385afu || pc == 0x8eb2bdu || pc == 0x8eb2e6u);
}

void Lufia2TransitionPollHook(CpuState *cpu, uint32_t entry) {
    if (!cpu->m_flag || cpu->DB != 0x83u)
        return;
    /* Reserve one refresh before the shortest scanline ends. */
    Lufia2RuntimePollRun(cpu, entry, Lufia2FieldTransitionPollIteration, 3u, true,
                         Lufia2TransitionPollHookOwned, 1264u);
}
#endif
#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_SAVE_STEPS)
typedef struct ActorFrameSaveEntry {
    uint32_t address;
    uint8_t fetched;
    bool saves_accumulator;
} ActorFrameSaveEntry;

static const ActorFrameSaveEntry frame_save_entries[] = {
    {0x8293c2u, 1u, true},  {0x8293c3u, 1u, false}, {0x8293c4u, 2u, false}, {0x868b48u, 1u, true},
    {0x868b49u, 1u, false}, {0x868b4au, 2u, false}, {0x86974fu, 1u, true},  {0x809378u, 1u, false},
    {0x809379u, 2u, false}, {0x84a5a8u, 1u, true},  {0x84a5a9u, 1u, false}, {0x84a5aau, 2u, false}};

const unsigned lufia2_frame_save_hook_count =
    sizeof frame_save_entries / sizeof frame_save_entries[0];

uint32_t Lufia2FrameSaveHookEntry(unsigned index) { return frame_save_entries[index].address; }

void Lufia2FrameSaveStepHook(CpuState *cpu, uint32_t entry) {
    const ActorFrameSaveEntry *selected = NULL;
    for (unsigned i = 0; i < sizeof frame_save_entries / sizeof frame_save_entries[0]; ++i)
        if (frame_save_entries[i].address == entry) {
            selected = frame_save_entries + i;
            break;
        }
    if (!selected)
        return;
    const unsigned cycles = 3u + (selected->saves_accumulator && !cpu->m_flag);
    const unsigned budget = cycles * LUFIA2_MAX_BUS_ACCESS_CLOCKS + LUFIA2_WRAM_REFRESH_CLOCKS;
    if (!Lufia2RuntimeSingleOpcodeSupported(cpu, entry, budget, (entry >> 12) == 0x809u))
        return;
    const Lufia2TimedOpcode opcode = {
        (uint16_t)entry, selected->fetched, (uint8_t)cycles, 0u, 0u, 0u};
    Lufia2TimedBus bus = {0};
    bus.cpu = cpu;
    bus.opcode = &opcode;
    bus.cycles = cycles;
    for (unsigned i = 0; i < opcode.fetched; ++i)
        (void)Lufia2TimedBusRead(&bus, entry + i);
    const Lufia2Memory memory = {Lufia2TimedBusRead, Lufia2TimedBusWrite, &bus, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2FrameWaitSaveRegistersStep(&memory, &state, entry);
    Lufia2TimedBusFinish(&bus, result.pc);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(1u, bus.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}

bool Lufia2DecompMenuWaitSaveHookOwned(uint32_t pc, void (*hook)(CpuState *, uint32_t)) {
    return ((pc >= 0x868b48u && pc <= 0x868b4au) || (pc >= 0x8293c2u && pc <= 0x8293c4u)) &&
           hook == Lufia2FrameSaveStepHook;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_POLL_RUNS)
#if defined(LUFIA2_HAVE_NATIVE_BOOT_NMI_WAIT)
#include "boot_nmi_wait.h"

void Lufia2BootNmiWaitHook(CpuState *cpu, uint32_t entry);

bool Lufia2DecompBootNmiWaitHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return hook == Lufia2BootNmiWaitHook && (pc == 0x808084u || pc == 0x808086u);
}

static Lufia2ExecutionResult BootNmiWaitIteration(const Lufia2Memory *memory, Lufia2CpuState *cpu,
                                                  uint32_t entry) {
    const Lufia2ExecutionResult load = Lufia2BootNmiWaitStep(memory, cpu, entry);
    if (load.flow != LUFIA2_EXECUTION_BOUNDARY || load.pc != entry + 2u)
        return load;
    return Lufia2BootNmiWaitStep(memory, cpu, load.pc);
}

void Lufia2BootNmiWaitHook(CpuState *cpu, uint32_t entry) {
    if ((entry != 0x808084u && entry != 0x808086u) || !g_snes ||
        cpu->coprocessor_master_cycles != cpu->master_cycles || cpu->m_flag != 1u ||
        cpu->x_flag != 1u || cpu->D || cpu->_flag_D ||
        !Lufia2DecompFrameRangeAllows(entry, entry + 2u, Lufia2DecompBootNmiWaitHookOwned) ||
        !Lufia2RuntimeSingleOpcodeSupported(cpu, entry, 80u, true))
        return;
    if (entry == 0x808084u &&
        Lufia2DecompFrameOwnedSpanBudget(entry, entry + 4u, Lufia2BootNmiWaitHook) >= 16u &&
        Lufia2RuntimePollRun(cpu, entry, BootNmiWaitIteration, 2u, true,
                             Lufia2DecompBootNmiWaitHookOwned, 1240u))
        return;
    const bool branch = entry == 0x808086u;
    const Lufia2TimedOpcode opcode = {(uint16_t)entry, 2u, branch ? 2u : 3u, 0u, 0u, branch};
    Lufia2TimedBus bus = {0};
    bus.cpu = cpu;
    bus.opcode = &opcode;
    bus.cycles = opcode.cycles;
    for (unsigned byte = 0u; byte < 2u; ++byte)
        (void)Lufia2TimedBusRead(&bus, entry + byte);
    const Lufia2Memory memory = {Lufia2TimedBusRead, NULL, &bus, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2BootNmiWaitStep(&memory, &state, entry);
    Lufia2TimedBusFinish(&bus, result.pc);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(1u, bus.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

typedef struct ActorFramePollEntry {
    uint32_t address;
    bool branch;
} ActorFramePollEntry;

static const ActorFramePollEntry frame_poll_entries[] = {
    {0x8293c8u, false}, {0x8293cau, true},  {0x83900eu, false}, {0x839010u, true},
    {0x8eb552u, false}, {0x8eb554u, true},  {0x868b4eu, false}, {0x868b50u, true},
    {0x869752u, false}, {0x869754u, true},
#if defined(LUFIA2_HAVE_NATIVE_FRAME_COUNTER_STEPS)
    {0x8293c6u, false}, {0x83900cu, false}, {0x8eb550u, false}, {0x868b4cu, false},
    {0x869750u, false}, {0x848d4du, false}, {0x848d4fu, false}, {0x848d51u, true},
#endif
#if defined(LUFIA2_HAVE_NATIVE_TEXT_FRAME_WAIT)
    {0x80bf0bu, false}, {0x80bf0du, false}, {0x80bf0fu, true},
#endif
#if defined(LUFIA2_HAVE_NATIVE_ADDITIONAL_FRAME_WAITS)
    {0x80937bu, false}, {0x80937du, false}, {0x80937fu, true},  {0x848363u, false},
    {0x848365u, false}, {0x848367u, true},  {0x84a5acu, false}, {0x84a5aeu, false},
    {0x84a5b0u, true},  {0x85851cu, false}, {0x85851eu, false}, {0x858520u, true},
    {0x85ec94u, false}, {0x85ec96u, false}, {0x85ec98u, true},  {0x85ecb7u, false},
    {0x85ecb9u, false}, {0x85ecbbu, true},  {0x8eb288u, false}, {0x8eb28au, false},
    {0x8eb28cu, true},  {0x8ec2c4u, false}, {0x8ec2c6u, false}, {0x8ec2c8u, true},
#endif
};

const unsigned lufia2_frame_poll_hook_count =
    sizeof frame_poll_entries / sizeof frame_poll_entries[0];

uint32_t Lufia2FramePollHookEntry(unsigned index) { return frame_poll_entries[index].address; }

static bool ActorBridgeFramePollSupported(const CpuState *cpu, uint32_t entry) {
    if (Lufia2RuntimePollRunSupported(cpu, entry, 1240u))
        return true;
    if (!g_snes || !g_snes->hdmaBeamOff || cpu->coprocessor_master_cycles != cpu->master_cycles)
        return false;
    return Lufia2RuntimeSingleOpcodeSupported(
        cpu, entry, 5u * LUFIA2_MAX_BUS_ACCESS_CLOCKS + LUFIA2_WRAM_REFRESH_CLOCKS, false);
}

/* Retire the existing semantic CMP/BEQ pair through the same timed bus.
 * Batch host dispatch and qualified pure-ROM fetch pairs. Every data read,
 * opcode clock, refresh charge and APU boundary retains its original order. */
static Lufia2ExecutionResult ActorBridgeFramePollIteration(const Lufia2Memory *memory,
                                                           Lufia2CpuState *state, uint32_t entry) {
    Lufia2PollIteration step =
#if defined(LUFIA2_HAVE_NATIVE_ADDITIONAL_FRAME_WAITS)
        Lufia2FrameWaitAdditionalStep;
#elif defined(LUFIA2_HAVE_NATIVE_FRAME_COUNTER_STEPS)
        Lufia2FrameWaitCounterStep;
#else
        Lufia2FrameWaitPollStep;
#endif
    Lufia2ExecutionResult result = step(memory, state, entry);
    if (result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == entry + 2u)
        result = step(memory, state, result.pc);
    return result;
}

void Lufia2FramePollStepHook(CpuState *cpu, uint32_t entry) {
    /* Try the independently certified, eventless counter interval before the
     * generic timed-dispatch window. Its own guards stop strictly before each
     * beam, refresh and interrupt edge, and preserves every APU flush;
     * ordinary polls keep the
     * original dispatcher, including line-end events. */
    if (Lufia2DecompFramePollIsCounterPair(entry) && Lufia2DecompFramePollTryIdle(cpu, entry))
        return;
    if (!ActorBridgeFramePollSupported(cpu, entry))
        return;
    unsigned index = 0u;
    while (index < sizeof frame_poll_entries / sizeof frame_poll_entries[0] &&
           frame_poll_entries[index].address != entry)
        ++index;
    if (index == sizeof frame_poll_entries / sizeof frame_poll_entries[0])
        return;
    const bool branch = frame_poll_entries[index].branch;
    if (cpu->m_flag && !cpu->D && g_snes->hdmaBeamOff &&
        Lufia2DecompFramePollIsCounterPair(entry) && Lufia2DecompFramePollBatchSupported(entry) &&
        Lufia2RuntimePollRunSupported(cpu, entry, 1240u)) {
        Lufia2RuntimePollRun(cpu, entry, ActorBridgeFramePollIteration, 2u, true, NULL, 1240u);
        return;
    }
    const bool read_counter = !branch;
    Lufia2TimedBus bus = {0};
    const Lufia2TimedOpcode opcode = {
        (uint16_t)entry,
        2u,
        (uint8_t)(read_counter ? 3u + !cpu->m_flag + ((cpu->D & 0xffu) != 0u) : 2u),
        0u,
        0u,
        branch};
    bus.cpu = cpu;
    bus.opcode = &opcode;
    bus.cycles = opcode.cycles;
    bus.word_start = read_counter && !cpu->m_flag ? 2u : 0u;
    bus.word_bank_wrap = true;
    for (unsigned byte = 0u; byte < 2u; ++byte)
        (void)Lufia2TimedBusRead(&bus, entry + byte);
    const Lufia2Memory memory = {Lufia2TimedBusRead, NULL, &bus, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result =
#if defined(LUFIA2_HAVE_NATIVE_ADDITIONAL_FRAME_WAITS)
        Lufia2FrameWaitAdditionalStep(&memory, &state, entry);
#elif defined(LUFIA2_HAVE_NATIVE_FRAME_COUNTER_STEPS)
        Lufia2FrameWaitCounterStep(&memory, &state, entry);
#else
        Lufia2FrameWaitPollStep(&memory, &state, entry);
#endif
    Lufia2TimedBusFinish(&bus, result.pc);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(1u, bus.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#if defined(LUFIA2_HAVE_NATIVE_COUNTER_WAIT)
void Lufia2CounterWaitHook(CpuState *cpu, uint32_t pc) {
    if (!Lufia2NativeWaitTryHook(cpu, pc))
        Lufia2FramePollStepHook(cpu, pc);
}

bool Lufia2NativeCounterWaitHookOwned(uint32_t pc, void (*hook)(CpuState *, uint32_t)) {
    return hook == Lufia2CounterWaitHook && Lufia2NativeCounterWaitPc(pc);
}
#endif
#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_DECISIONS)
#include "frame_decision_clock.h"
#include "lufia2/battle_input_steps.h"
#include "lufia2/world_scene_returns.h"
#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_LOOP)
#include "world_frame_owner.h"
#endif

void Lufia2FrameDecisionHook(CpuState *cpu, uint32_t entry);

static uint32_t FrameDecisionHookEnd(uint32_t pc, InterpPreOpcodeHook hook) {
    if (hook != Lufia2FrameDecisionHook)
        return 0u;
    switch (pc & 0x7fffffu) {
    case 0x05ec85u:
        return (pc & 0xff0000u) | 0xec8bu;
    case 0x05ec8fu:
        return (pc & 0xff0000u) | 0xec94u;
    case 0x06925cu:
        return (pc & 0xff0000u) | 0x9261u;
    case 0x069264u:
        return (pc & 0xff0000u) | 0x9276u;
    case 0x069288u:
        return (pc & 0xff0000u) | 0x9290u;
    default:
        return 0u;
    }
}

bool Lufia2DecompFrameDecisionHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return FrameDecisionHookEnd(pc, hook) != 0u;
}

static unsigned PlanFrameDecision(const CpuState *cpu, uint32_t entry, FixedSpanOpcode *timing) {
    switch (entry) {
    case 0x85ec85u:
        timing[0] = (FixedSpanOpcode){0xec85u, 4u, 5u, 1u};
        timing[1] = (FixedSpanOpcode){0xec89u, 2u, cpu->ram[0x12f3u] ? 2u : 3u, 0u};
        return 2u;
    case 0x85ec8fu:
        timing[0] = (FixedSpanOpcode){0xec8fu, 1u, 2u, 0u};
        timing[1] = (FixedSpanOpcode){0xec90u, 4u, 5u, 1u};
        return 2u;
    case 0x86925cu:
        timing[0] = (FixedSpanOpcode){0x925cu, 3u, 4u, 1u};
        timing[1] = (FixedSpanOpcode){0x925fu, 2u, cpu->ram[0x057cu] ? 2u : 3u, 0u};
        return 2u;
    case 0x869264u: {
        const bool column_centered = (cpu->ram[0x11e8u] & 15u) == 8u;
        const bool row_centered = (cpu->ram[0x11eau] & 15u) == 8u;
        timing[0] = (FixedSpanOpcode){0x9264u, 3u, 4u, 1u};
        timing[1] = (FixedSpanOpcode){0x9267u, 2u, 2u, 0u};
        timing[2] = (FixedSpanOpcode){0x9269u, 2u, 2u, 0u};
        timing[3] = (FixedSpanOpcode){0x926bu, 2u, column_centered ? 2u : 3u, 0u};
        if (!column_centered)
            return 4u;
        timing[4] = (FixedSpanOpcode){0x926du, 3u, 4u, 1u};
        timing[5] = (FixedSpanOpcode){0x9270u, 2u, 2u, 0u};
        timing[6] = (FixedSpanOpcode){0x9272u, 2u, 2u, 0u};
        timing[7] = (FixedSpanOpcode){0x9274u, 2u, row_centered ? 2u : 3u, 0u};
        return 8u;
    }
    case 0x869288u:
        timing[0] = (FixedSpanOpcode){0x9288u, 3u, 4u, 1u};
        timing[1] = (FixedSpanOpcode){0x928bu, 3u, 4u, 1u};
        timing[2] =
            (FixedSpanOpcode){0x928eu, 2u, (cpu->ram[0x1710u] | cpu->ram[0x1711u]) ? 3u : 2u, 0u};
        return 3u;
    default:
        return 0u;
    }
}

void Lufia2FrameDecisionHook(CpuState *cpu, uint32_t entry) {
    const uint32_t end = FrameDecisionHookEnd(entry, Lufia2FrameDecisionHook);
    if (!end || entry < 0x800000u || cpu->D || cpu->_flag_D || cpu->m_flag != 1u || cpu->x_flag ||
        ((entry >> 16) == 0x86u && cpu->DB != 0x86u) || !g_snes || g_snes->vPos >= 262u ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->master_cycles != cpu->coprocessor_master_cycles ||
        cpu->master_cycles > UINT64_MAX - 256u ||
        Lufia2DecompFrameSpanBudget(entry, end, Lufia2FrameDecisionHook) < 8u ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, 256u, 0x1ffcu, false, false))
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return;
#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_LOOP)
    if (entry == 0x86925cu && Lufia2DecompWorldFrameCanResume(cpu))
        return;
#endif
    FixedSpanOpcode timing[8];
    const unsigned count = PlanFrameDecision(cpu, entry, timing);
    if (!count)
        return;
    FixedSpanClock clock = {
        .cpu = cpu, .bank = entry & 0xff0000u, .timing = timing, .count = count};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    Lufia2ExecutionResult result;
    switch (entry) {
    case 0x85ec85u:
        result = Lufia2BattleCheckSpriteRequest(&memory, &state);
        break;
    case 0x85ec8fu:
        result = Lufia2BattleClearSpriteRequest(&memory, &state);
        break;
    case 0x86925cu:
        result = Lufia2WorldMapCheckFrameMovement(&memory, &state);
        break;
    case 0x869264u:
        result = Lufia2WorldMapCheckFramePosition(&memory, &state);
        break;
    default:
        result = Lufia2WorldMapCheckFramePlaneState(&memory, &state);
        break;
    }
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY);
    assert(clock.index == count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

typedef struct NativeFrameWait {
    uint32_t entry;
    uint32_t counter;
    bool saves_accumulator;
    bool saves_status;
} NativeFrameWait;

static const NativeFrameWait native_frame_waits[] = {
    [LUFIA2_FRAME_WAIT_PRESERVE_STATUS] = {0x809378u, 0x80937bu, false, true},
    [LUFIA2_FRAME_WAIT_TEXT] = {0x80bf0bu, 0x80bf0bu, false, false},
    [LUFIA2_FRAME_WAIT_MENU_CHANGE] = {0x8293c2u, 0x8293c6u, true, true},
    [LUFIA2_FRAME_WAIT_FIELD] = {0x83900cu, 0x83900cu, false, false},
    [LUFIA2_FRAME_WAIT_FIELD_SELECTION] = {0x848363u, 0x848363u, false, false},
    [LUFIA2_FRAME_WAIT_ANCIENT_CAVE] = {0x848d4du, 0x848d4du, false, false},
    [LUFIA2_FRAME_WAIT_PRESERVE_ACCUMULATOR] = {0x84a5a8u, 0x84a5acu, true, true},
    [LUFIA2_FRAME_WAIT_FIELD_DIAGNOSTICS] = {0x85851cu, 0x85851cu, false, false},
    [LUFIA2_FRAME_WAIT_MENU] = {0x868b48u, 0x868b4cu, true, true},
    [LUFIA2_FRAME_WAIT_WORLD] = {0x86974fu, 0x869750u, true, false},
    [LUFIA2_FRAME_WAIT_TRANSITION] = {0x8eb288u, 0x8eb288u, false, false},
    [LUFIA2_FRAME_WAIT_ITEM_REGION] = {0x8eb550u, 0x8eb550u, false, false},
};

static bool NativeFrameWaitWindow(const CpuState *cpu, uint32_t pc) {
    const unsigned budget = 128u;
    if (cpu->D || cpu->coprocessor_master_cycles != cpu->master_cycles ||
        (cpu->host_return_valid != 0u && cpu->host_return_valid != 2u) ||
        cpu->master_cycles > UINT64_MAX - budget ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, pc, 0x1ffdu, true, 1363u, budget) ||
        !g_snes->hdmaBeamOff || g_snes->vPos >= 262u)
        return false;
    const unsigned remaining = (g_snes->vPos < 225u ? 225u : 262u) - g_snes->vPos;
    if (remaining * 1364u - g_snes->hPos <= budget)
        return false;
    return Lufia2RuntimeRefreshAligned(cpu);
}

static FixedSpanOpcode NativeFrameWaitOpcode(const NativeFrameWait *wait, const CpuState *cpu,
                                             uint32_t pc) {
    const uint8_t accumulator = (uint8_t)(1u + !cpu->m_flag);
    FixedSpanOpcode opcode = {(uint16_t)pc, 1u, 0u, 0u};
    if (pc == wait->counter) {
        opcode.fetched = 2u;
        opcode.cycles = (uint8_t)(2u + accumulator);
        opcode.data_bytes = accumulator;
    } else if (pc < wait->counter) {
        const uint32_t status = wait->entry + wait->saves_accumulator;
        if (wait->saves_accumulator && pc == wait->entry) {
            opcode.cycles = (uint8_t)(2u + accumulator);
            opcode.data_bytes = accumulator;
        } else if (wait->saves_status && pc == status) {
            opcode.cycles = 3u;
            opcode.data_bytes = 1u;
        } else if (wait->saves_status && pc == status + 1u) {
            opcode.fetched = 2u;
            opcode.cycles = 3u;
        }
    }
    return opcode;
}

RecompReturn Lufia2RunNativeFrameWait(CpuState *cpu, Lufia2FrameWaitEntry entry) {
    const NativeFrameWait *wait = &native_frame_waits[entry];
    const ActorBridgeFrame initial = {cpu->S, cpu->host_return_valid, UINT32_MAX};
    if (cpu->S < 0x1f20u || !NativeFrameWaitWindow(cpu, wait->entry))
        return Lufia2BridgeFallback(cpu, &initial, wait->entry);
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    uint32_t pc = wait->entry;
    for (unsigned steps = 0u; steps < 4u && pc <= wait->counter; ++steps) {
        if (!NativeFrameWaitWindow(cpu, pc))
            break;
        const FixedSpanOpcode opcode = NativeFrameWaitOpcode(wait, cpu, pc);
        assert(opcode.cycles);
        FixedSpanClock clock = {0};
        clock.cpu = cpu;
        clock.bank = pc & 0xff0000u;
        clock.timing = &opcode;
        clock.count = 1u;
        const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
        Lufia2CpuState state;
        Lufia2BridgeLoadCpuState(cpu, &state);
        const Lufia2ExecutionResult result =
            pc < wait->counter ? Lufia2FrameWaitRegisterStep(&memory, &state, pc)
                               : Lufia2FrameWaitAdditionalStep(&memory, &state, pc);
        Lufia2BridgeStoreCpuState(cpu, &state);
        BeginFixedSpanOpcode(&clock);
        assert(clock.index == 1u && !clock.remaining && result.flow == LUFIA2_EXECUTION_BOUNDARY &&
               result.pc > pc);
        pc = result.pc;
    }
    return interp_tier_dispatch_tail(cpu, pc, pc, frame.entry_s, frame.hrv);
}
#endif

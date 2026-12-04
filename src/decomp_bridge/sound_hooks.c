#include "sound_hooks.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "native_opcode_window.h"
#include "runtime_timing.h"
#include "snes/snes.h"
#include "snesrecomp_platform/beam_clock.h"

extern Snes *g_snes;

#if defined(LUFIA2_HAVE_NATIVE_SOUND_POLLS)
static const uint32_t sound_poll_entries[] = {
    0x80994bu, 0x809997u, 0x8098f7u, 0x80980du, 0x809868u, 0x809a0fu, 0x809a17u, 0x809a26u,
    0x809a2cu, 0x809399u, 0x8093a1u, 0x809c18u, 0x809c30u, 0x809c40u, 0x809c69u};

const unsigned lufia2_sound_poll_hook_count =
    sizeof sound_poll_entries / sizeof sound_poll_entries[0];

uint32_t Lufia2SoundPollHookEntry(unsigned index) { return sound_poll_entries[index]; }

#if !defined(LUFIA2_HAVE_NATIVE_SOUND_POLL_RUNS)
typedef struct ActorBridgeSoundPollBus {
    CpuState *cpu;
    uint64_t data_master;
    unsigned data_bytes;
    unsigned progress_mask;
} ActorBridgeSoundPollBus;

static uint8_t ActorBridgeSoundPollRead(void *context, uint32_t address) {
    ActorBridgeSoundPollBus *bus = context;
    bool progress = false;
    bus->data_master += cpu_region_speed(address);
    ++bus->data_bytes;
    const uint8_t value = Lufia2DecompFrameReturnReadByte(bus->cpu, address, &progress);
    if (progress)
        bus->progress_mask = 1u;
    return value;
}

void Lufia2SoundPollHook(CpuState *cpu, uint32_t entry) {
    if (!g_snes || !g_snes->apu || cpu->m_flag != (entry != 0x809c18u))
        return;
    if (!Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1ff8u, true, 800u, 256u))
        return;
    ActorBridgeSoundPollBus bus = {cpu, 0u, 0u, 0u};
    const Lufia2Memory memory = {ActorBridgeSoundPollRead, NULL, &bus, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2SoundPollStep(&memory, &state, entry);
    if (result.flow != LUFIA2_EXECUTION_BOUNDARY || result.pc == entry)
        return;
    const unsigned fetched = result.pc - entry;
    const uint64_t master = fetched * cpu_region_speed(entry) + bus.data_master;
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnAccountOpcode(cpu, fetched + bus.data_bytes, master,
                                         bus.progress_mask != 0u);
    Lufia2DecompFrameReturnComplete(1u, bus.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif
#endif

#if defined(LUFIA2_HAVE_NATIVE_SOUND_UPLOAD_STEPS)
static const uint32_t sound_upload_entries[] = {0x809969u, 0x80997du, 0x809988u, 0x80998bu,
                                                0x80999du};

const unsigned lufia2_sound_upload_hook_count =
    sizeof sound_upload_entries / sizeof sound_upload_entries[0];

uint32_t Lufia2SoundUploadHookEntry(unsigned index) { return sound_upload_entries[index]; }

static const Lufia2TimedOpcode sound_upload_opcodes[] = {
    {0x9969u, 2u, 3u, 1u, 0u, 0u}, {0x996bu, 4u, 5u, 0u, 0u, 0u}, {0x996fu, 2u, 3u, 1u, 0u, 0u},
    {0x9971u, 4u, 5u, 0u, 0u, 0u}, {0x9975u, 2u, 3u, 1u, 0u, 0u}, {0x9977u, 2u, 2u, 0u, 0u, 0u},
    {0x9979u, 4u, 5u, 0u, 0u, 0u}, {0x997du, 3u, 4u, 0u, 1u, 0u}, {0x9980u, 2u, 3u, 1u, 0u, 0u},
    {0x9982u, 1u, 2u, 0u, 0u, 0u}, {0x9983u, 2u, 2u, 0u, 0u, 1u}, {0x9988u, 3u, 4u, 0u, 1u, 0u},
    {0x998bu, 2u, 3u, 1u, 0u, 0u}, {0x998du, 1u, 2u, 0u, 0u, 0u}, {0x998eu, 2u, 2u, 0u, 0u, 1u},
    {0x9993u, 2u, 3u, 1u, 0u, 0u}, {0x9995u, 2u, 2u, 0u, 0u, 0u}, {0x999du, 2u, 5u, 1u, 0u, 0u},
    {0x999fu, 2u, 5u, 1u, 0u, 0u}, {0x99a1u, 3u, 3u, 0u, 0u, 0u}, {0x99a4u, 1u, 2u, 0u, 0u, 0u},
    {0x99a5u, 1u, 2u, 0u, 0u, 0u}, {0x99a6u, 2u, 2u, 0u, 0u, 1u}, {0x99a8u, 2u, 2u, 0u, 0u, 0u},
    {0x99aau, 4u, 5u, 0u, 0u, 0u}, {0x9c23u, 2u, 6u, 1u, 0u, 0u}, {0x9c25u, 1u, 2u, 0u, 0u, 0u},
    {0x9c26u, 1u, 3u, 0u, 0u, 0u}, {0x9c27u, 2u, 2u, 0u, 0u, 0u}, {0x9c29u, 2u, 3u, 0u, 0u, 0u},
    {0x9c2bu, 1u, 3u, 0u, 0u, 0u}, {0x9c2cu, 2u, 6u, 1u, 0u, 0u}, {0x9c2eu, 1u, 2u, 0u, 0u, 0u},
    {0x9c2fu, 1u, 3u, 0u, 0u, 0u}, {0x9c35u, 1u, 2u, 0u, 0u, 0u}, {0x9c36u, 2u, 3u, 0u, 0u, 0u},
    {0x9c38u, 3u, 5u, 0u, 0u, 0u}, {0x9c3bu, 2u, 3u, 0u, 0u, 0u}, {0x9c3du, 1u, 2u, 0u, 0u, 0u},
    {0x9c3eu, 2u, 2u, 0u, 0u, 1u}, {0x9c49u, 1u, 3u, 0u, 0u, 0u}, {0x9c4au, 2u, 3u, 0u, 0u, 0u},
    {0x9c4cu, 2u, 7u, 1u, 0u, 0u}, {0x9c4eu, 1u, 2u, 0u, 0u, 0u}, {0x9c4fu, 1u, 2u, 0u, 0u, 0u},
    {0x9c50u, 1u, 2u, 0u, 0u, 0u}, {0x9c51u, 2u, 7u, 1u, 0u, 0u}, {0x9c53u, 1u, 2u, 0u, 0u, 0u},
    {0x9c54u, 1u, 2u, 0u, 0u, 0u}, {0x9c55u, 3u, 5u, 0u, 0u, 0u}, {0x9c58u, 2u, 3u, 0u, 0u, 0u},
    {0x9c5au, 3u, 3u, 0u, 0u, 0u}, {0x9c5du, 2u, 2u, 0u, 0u, 0u}, {0x9c5fu, 1u, 2u, 0u, 0u, 0u},
    {0x9c60u, 3u, 4u, 0u, 0u, 0u}, {0x9c63u, 2u, 2u, 0u, 0u, 0u}, {0x9c65u, 1u, 4u, 0u, 0u, 0u},
    {0x9c66u, 3u, 4u, 0u, 0u, 0u}};

const unsigned lufia2_sound_transfer_hook_count =
    sizeof sound_upload_opcodes / sizeof sound_upload_opcodes[0];

uint32_t Lufia2SoundTransferHookEntry(unsigned index) {
    return 0x800000u | sound_upload_opcodes[index].pc;
}

static void SoundTimedWrite(void *context, uint32_t address, uint8_t value) {
    Lufia2TimedBus *bus = context;
    if (!bus->opcode || (bus->opcode->pc != 0x9c38u && bus->opcode->pc != 0x9c55u)) {
        Lufia2TimedBusWrite(context, address, value);
        return;
    }
    bus->master += cpu_region_speed(address);
    if (bus->transfers++ == bus->opcode->fetched) {
        bus->word_value = value;
    } else {
        const uint16_t word = bus->word_value | (uint16_t)value << 8;
        bool progress = false;
        Lufia2DecompFrameReturnWriteWord(bus->cpu, address - 1u, address, word, &progress);
        bus->progress |= progress;
    }
}

static const Lufia2TimedOpcode *ActorBridgeSoundOpcode(uint16_t pc) {
    static uint8_t slots[2][256];
    static bool indexed;
    const unsigned count = sizeof sound_upload_opcodes / sizeof sound_upload_opcodes[0];
    _Static_assert(sizeof sound_upload_opcodes / sizeof sound_upload_opcodes[0] < 256u,
                   "sound opcode index must fit its slot representation");
    if (!indexed) {
        for (unsigned i = 0; i < count; ++i) {
            const unsigned page = sound_upload_opcodes[i].pc >> 8;
            if (page != 0x99u && page != 0x9cu)
                continue;
            uint8_t *slot = &slots[page == 0x9cu][sound_upload_opcodes[i].pc & 255u];
            if (!*slot)
                *slot = (uint8_t)(i + 1u);
        }
        indexed = true;
    }
    const unsigned page = pc >> 8;
    if (page == 0x99u || page == 0x9cu) {
        const unsigned slot = slots[page == 0x9cu][pc & 255u];
        if (slot)
            return sound_upload_opcodes + slot - 1u;
    }
    /* An additional metadata page remains correct before its index is added. */
    for (unsigned i = 0; i < count; ++i)
        if (sound_upload_opcodes[i].pc == pc)
            return sound_upload_opcodes + i;
    return NULL;
}

static void ActorBridgeSoundUploadCheckpoint(void *context, Lufia2CpuState *state, uint32_t pc) {
    Lufia2TimedBus *bus = context;
    Lufia2TimedBusFinish(bus, pc);
    Lufia2BridgeStoreCpuState(bus->cpu, state);
    const Lufia2TimedOpcode *op = ActorBridgeSoundOpcode((uint16_t)pc);
    if (!op)
        return;
    bus->opcode = op;
    bus->word_start = op->pc == 0x9c4cu || op->pc == 0x9c51u ? 5u : 0u;
    bus->word_bank_wrap = false;
    bus->master = 0u;
    bus->transfers = 0u;
    bus->progress = false;
    bus->cycles = op->cycles + (op->direct && (state->direct_page & 0xffu)) +
                  (op->indexed && state->y >= 0x100u);
    Lufia2TimedBusFetch(bus, pc, op->fetched, true);
}

static unsigned ActorBridgeSoundTransferBudget(uint32_t entry) {
    unsigned cycles, fetched;
    switch (entry) {
    case 0x809969u:
        cycles = 26u;
        fetched = 20u;
        break;
    case 0x80997du:
        cycles = 31u;
        fetched = 20u;
        break;
    case 0x809988u:
        cycles = 18u;
        fetched = 12u;
        break;
    case 0x80998bu:
        cycles = 13u;
        fetched = 9u;
        break;
    case 0x80999du:
        cycles = 27u;
        fetched = 17u;
        break;
    case 0x809c23u:
        cycles = 16u;
        fetched = 8u;
        break;
    case 0x809c2bu:
        cycles = 14u;
        fetched = 5u;
        break;
    case 0x809c35u:
        cycles = 18u;
        fetched = 11u;
        break;
    case 0x809c36u:
        cycles = 16u;
        fetched = 10u;
        break;
    case 0x809c3bu:
        cycles = 8u;
        fetched = 5u;
        break;
    case 0x809c49u:
        cycles = 59u;
        fetched = 32u;
        break;
    default:
        return 0u;
    }
    return fetched * cpu_region_speed(entry) + (cycles - fetched) * LUFIA2_MAX_BUS_ACCESS_CLOCKS +
           LUFIA2_WRAM_REFRESH_CLOCKS;
}

static bool SoundSingleOpcodeSupported(const CpuState *cpu, uint32_t entry, unsigned budget) {
    return Lufia2RuntimeSingleOpcodeSupported(cpu, entry, budget, (entry >> 12) == 0x809u);
}

static bool ActorBridgeSoundGroupSupported(const CpuState *cpu, uint32_t entry);

static bool ActorBridgeSoundTransferSupported(const CpuState *cpu, uint32_t entry) {
    if (cpu->x_flag || cpu->D || cpu->_flag_D)
        return false;
    const unsigned budget = ActorBridgeSoundTransferBudget(entry);
    return budget && ActorBridgeSoundGroupSupported(cpu, entry) &&
           Lufia2RuntimeTimingWindowSupported(cpu, entry, 0x1ff8u, budget);
}

static bool ActorBridgeSoundPayloadProgress(CpuState *cpu, uint32_t entry) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) ||                                   \
    (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    (void)cpu;
    (void)entry;
    return false;
#else
    const bool more = cpu->X >= 3u;
    const FixedSpanOpcode timing[] = {
        {0x999du, 2u, 5u, 2u}, {0x999fu, 2u, 5u, 2u}, {0x99a1u, 3u, 3u, 0u},
        {0x99a4u, 1u, 2u, 0u}, {0x99a5u, 1u, 2u, 0u}, {0x99a6u, 2u, (uint8_t)(2u + more), 0u},
        {0x99a8u, 2u, 2u, 0u}, {0x99aau, 4u, 5u, 1u}};
    FixedSpanClock clock = {
        .cpu = cpu, .bank = 0x800000u, .timing = timing, .count = more ? 6u : 8u};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2SoundUploadStep(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock);
    assert(result.pc == (more ? 0x809969u : 0x8099aeu) && clock.index == clock.count &&
           !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
    return true;
#endif
}

static void ActorBridgeRunSoundUpload(CpuState *cpu, uint32_t entry) {
    if (entry == 0x80999du && ActorBridgeSoundPayloadProgress(cpu, entry))
        return;
    Lufia2TimedBus bus = {0};
    bus.cpu = cpu;
    const Lufia2Memory memory = {Lufia2TimedBusRead, SoundTimedWrite, &bus,
                                 ActorBridgeSoundUploadCheckpoint, &bus};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2SoundUploadStep(&memory, &state, entry);
    if (result.flow != LUFIA2_EXECUTION_BOUNDARY || result.pc == entry)
        return;
    Lufia2TimedBusFinish(&bus, result.pc);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(bus.count, bus.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}

void Lufia2SoundUploadHook(CpuState *cpu, uint32_t entry) {
    if (cpu->m_flag != 1u || !ActorBridgeSoundTransferSupported(cpu, entry))
        return;
    ActorBridgeRunSoundUpload(cpu, entry);
}
#endif
#if defined(LUFIA2_HAVE_NATIVE_SOUND_HANDSHAKE_STEPS)
static const uint32_t sound_branch_entries[] = {
    0x80994fu, 0x80999bu, 0x8098fau, 0x809811u, 0x80986cu, 0x809a13u,
    0x809a1bu, 0x809a2au, 0x809a30u, 0x80939du, 0x8093a5u, 0x809c1bu,
    0x809c33u, 0x809c43u, 0x809c6cu, 0x809c47u, 0x809c6eu};

const unsigned lufia2_sound_branch_hook_count =
    sizeof sound_branch_entries / sizeof sound_branch_entries[0];

uint32_t Lufia2SoundBranchHookEntry(unsigned index) { return sound_branch_entries[index]; }
static const uint32_t boot_sound_entries[] = {0x809c23u, 0x809c2bu, 0x809c35u,
                                              0x809c36u, 0x809c3bu, 0x809c49u};

const unsigned lufia2_boot_sound_hook_count =
    sizeof boot_sound_entries / sizeof boot_sound_entries[0];

uint32_t Lufia2BootSoundHookEntry(unsigned index) { return boot_sound_entries[index]; }

void Lufia2SoundBranchHook(CpuState *cpu, uint32_t entry) {
    const uint32_t next = Lufia2SoundPollBranchTarget(entry, cpu->_flag_Z, cpu->_flag_V);
    const unsigned budget = 2u * cpu_region_speed(entry) + 6u + LUFIA2_WRAM_REFRESH_CLOCKS;
    if (next == entry || !SoundSingleOpcodeSupported(cpu, entry, budget))
        return;
    bool progress = false;
    (void)Lufia2DecompFrameReturnReadByte(cpu, entry, &progress);
    (void)Lufia2DecompFrameReturnReadByte(cpu, entry + 1u, &progress);
    const unsigned taken = next != entry + 2u;
    Lufia2DecompFrameReturnAccountOpcode(cpu, 2u + taken, 2u * cpu_region_speed(entry) + taken * 6u,
                                         false);
    Lufia2DecompFrameReturnComplete(1u, 0u);
    interp_bridge_pre_opcode_redirect(next);
}
static void ActorBridgeRunBootSound(CpuState *cpu, uint32_t entry) {
    Lufia2TimedBus bus = {0};
    bus.cpu = cpu;
    const Lufia2Memory memory = {Lufia2TimedBusRead, SoundTimedWrite, &bus,
                                 ActorBridgeSoundUploadCheckpoint, &bus};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2BootSoundTransferStep(&memory, &state, entry);
    if (result.flow != LUFIA2_EXECUTION_BOUNDARY || result.pc == entry)
        return;
    Lufia2TimedBusFinish(&bus, result.pc);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(bus.count, bus.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}

void Lufia2BootSoundHook(CpuState *cpu, uint32_t entry) {
    if (cpu->m_flag != (entry != 0x809c3bu) || !ActorBridgeSoundTransferSupported(cpu, entry))
        return;
    ActorBridgeRunBootSound(cpu, entry);
}
#endif
#if defined(LUFIA2_HAVE_NATIVE_SOUND_UPLOAD_STEPS) && defined(LUFIA2_HAVE_NATIVE_SOUND_POLL_RUNS)
void Lufia2SoundPollRunHook(CpuState *cpu, uint32_t entry);

static bool ActorBridgeSoundPollHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
#if defined(LUFIA2_HAVE_NATIVE_SOUND_HANDSHAKE_STEPS)
    if (hook == Lufia2SoundBranchHook)
        return Lufia2SoundPollBranchTarget(pc, 0u, 0u) != pc;
#endif
    if (hook != Lufia2SoundPollRunHook)
        return false;
    switch (pc) {
    case 0x80994bu:
    case 0x809997u:
    case 0x8098f7u:
    case 0x80980du:
    case 0x809868u:
    case 0x809a0fu:
    case 0x809a17u:
    case 0x809a26u:
    case 0x809a2cu:
    case 0x809399u:
    case 0x8093a1u:
    case 0x809c18u:
    case 0x809c30u:
    case 0x809c40u:
    case 0x809c69u:
        return true;
    default:
        return false;
    }
}

static void ActorBridgeSoundPollStep(CpuState *cpu, uint32_t entry, unsigned fetched) {
    unsigned index = 0u;
    while (index < sizeof sound_poll_entries / sizeof sound_poll_entries[0] &&
           sound_poll_entries[index] != entry)
        ++index;
    if (index == sizeof sound_poll_entries / sizeof sound_poll_entries[0])
        return;
    const unsigned data = cpu->m_flag ? 1u : 2u;
    const unsigned budget = fetched * cpu_region_speed(entry) +
                            data * LUFIA2_MAX_BUS_ACCESS_CLOCKS + LUFIA2_WRAM_REFRESH_CLOCKS;
    if (!SoundSingleOpcodeSupported(cpu, entry, budget))
        return;
    Lufia2TimedBus bus = {0};
    const Lufia2TimedOpcode opcode = {
        (uint16_t)entry, (uint8_t)fetched, (uint8_t)(fetched + data), 0u, 0u, 0u};
    bus.cpu = cpu;
    bus.opcode = &opcode;
    bus.cycles = opcode.cycles;
    bus.word_start = cpu->m_flag ? 0u : fetched;
    for (unsigned byte = 0u; byte < fetched; ++byte)
        (void)Lufia2TimedBusRead(&bus, entry + byte);
    const Lufia2Memory memory = {Lufia2TimedBusRead, NULL, &bus, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2SoundPollStep(&memory, &state, entry);
    Lufia2TimedBusFinish(&bus, result.pc);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(1u, bus.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}

void Lufia2SoundPollRunHook(CpuState *cpu, uint32_t entry) {
    if (cpu->m_flag != (entry != 0x809c18u))
        return;
    const bool absolute = entry == 0x8098f7u || entry == 0x809c18u || entry == 0x809c30u ||
                          entry == 0x809c40u || entry == 0x809c69u;
    const unsigned fetched = absolute ? 3u : 4u;
    if (!Lufia2RuntimePollRun(cpu, entry, Lufia2SoundPollIteration, fetched, true,
                              ActorBridgeSoundPollHookOwned, 1240u))
        ActorBridgeSoundPollStep(cpu, entry, fetched);
}
#endif
#if defined(LUFIA2_HAVE_NATIVE_SOUND_TRANSFER_OPCODES)
#if defined(LUFIA2_HAVE_NATIVE_SOUND_PAYLOAD_PAIR)
static bool ActorBridgeSoundPayloadPair(CpuState *cpu, uint32_t entry);
#endif
void Lufia2SoundTransferOpcodeHook(CpuState *cpu, uint32_t entry) {
    if (g_interp_bridge_pc_hook)
        return;
#if defined(LUFIA2_HAVE_NATIVE_SOUND_PAYLOAD_PAIR)
    if (entry == 0x809969u && ActorBridgeSoundPayloadPair(cpu, entry))
        return;
#endif
    const Lufia2TimedOpcode *opcode = ActorBridgeSoundOpcode((uint16_t)entry);
    const bool wide =
        entry == 0x809c38u || entry == 0x809c3bu || (entry >= 0x809c4cu && entry <= 0x809c58u);
    if (!opcode || entry >> 16 != 0x80u || cpu->m_flag != !wide || cpu->x_flag || cpu->D ||
        cpu->_flag_D)
        return;
    if (ActorBridgeSoundTransferSupported(cpu, entry)) {
        if (entry >= 0x809c00u)
            ActorBridgeRunBootSound(cpu, entry);
        else
            ActorBridgeRunSoundUpload(cpu, entry);
        return;
    }
    if (!g_snes || cpu->coprocessor_master_cycles != cpu->master_cycles ||
        (!g_snes->hdmaBeamOff && g_interp_bridge_pc_hook))
        return;
    const unsigned cycles = opcode->cycles + opcode->branch + (opcode->indexed && cpu->Y >= 0x100u);
    const unsigned budget = cycles * LUFIA2_MAX_BUS_ACCESS_CLOCKS + LUFIA2_WRAM_REFRESH_CLOCKS;
    if (!SoundSingleOpcodeSupported(cpu, entry, budget))
        return;
    Lufia2TimedBus bus = {0};
    bus.cpu = cpu;
    const Lufia2Memory memory = {Lufia2TimedBusRead, SoundTimedWrite, &bus, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    ActorBridgeSoundUploadCheckpoint(&bus, &state, entry);
    const Lufia2ExecutionResult result = entry >= 0x809c00u
                                             ? Lufia2BootSoundOpcodeStep(&memory, &state, entry)
                                             : Lufia2SoundUploadOpcodeStep(&memory, &state, entry);
    Lufia2TimedBusFinish(&bus, result.pc);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(bus.count, bus.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif
#if defined(LUFIA2_HAVE_NATIVE_SOUND_SOURCE_CLOCK)
#include "lufia2/sound_source.h"

static const struct {
    uint32_t first;
    uint16_t second;
    uint32_t finish;
} sound_source_pairs[] = {{0x809953u, 0x995eu, 0x809969u},
                          {0x809815u, 0x9823u, 0x809831u},
                          {0x809848u, 0x9856u, 0x809864u}};

const unsigned lufia2_sound_source_hook_count =
    sizeof sound_source_pairs / sizeof sound_source_pairs[0];

uint32_t Lufia2SoundSourceHookEntry(unsigned index) { return sound_source_pairs[index].first; }

void Lufia2SoundSourcePairHook(CpuState *cpu, uint32_t entry);

bool Lufia2SoundSourceHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    if (hook != Lufia2SoundSourcePairHook)
        return false;
    for (unsigned i = 0u; i < sizeof sound_source_pairs / sizeof *sound_source_pairs; ++i)
        if (pc == sound_source_pairs[i].first)
            return true;
    return false;
}

static bool SoundSourceMemory(uint8_t bank, uint16_t source) {
    if (bank == 0x7eu || bank == 0x7fu)
        return true;
    if ((bank < 0x40u || (bank >= 0x80u && bank < 0xc0u)) && source < 0x1fffu)
        return true;
    return (bank & 0x7fu) < 0x50u && source >= 0x8000u;
}

void Lufia2SoundSourcePairHook(CpuState *cpu, uint32_t entry) {
    unsigned operation = 0u;
    while (operation < sizeof sound_source_pairs / sizeof *sound_source_pairs &&
           sound_source_pairs[operation].first != entry)
        ++operation;
    if (operation == sizeof sound_source_pairs / sizeof *sound_source_pairs || cpu != &g_cpu ||
        cpu->m_flag != 1u || cpu->x_flag || cpu->D || cpu->_flag_D || cpu->Y > 0xfffdu ||
        !SoundSourceMemory(cpu->DB, cpu->Y) || !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - 256u ||
        !Lufia2RuntimeTimingWindowSupported(cpu, entry, 0x1fffu, 256u) || !g_snes->cart ||
        g_snes->cart->type != CART_LOROM || !g_snes->cart->rom || g_snes->cart->romSize < 0x1969u ||
        Lufia2DecompFrameOwnedSpanBudget(entry, entry + 1u, Lufia2SoundSourcePairHook) < 8u ||
        !Lufia2DecompFrameRangeAllows(entry, sound_source_pairs[operation].finish,
                                      Lufia2SoundSourceHookOwned))
        return;
    const uint16_t first = (uint16_t)entry;
    const uint16_t second = sound_source_pairs[operation].second;
    const FixedSpanOpcode timing[] = {{first, 3u, (uint8_t)(4u + (cpu->Y >= 0x100u)), 1u},
                                      {first + 3u, 2u, 3u, 1u},
                                      {first + 5u, 1u, 2u, 0u},
                                      {first + 6u, 2u, 3u, 0u},
                                      {second, 3u, (uint8_t)(4u + (cpu->Y + 1u >= 0x100u)), 1u},
                                      {second + 3u, 2u, 3u, 1u},
                                      {second + 5u, 1u, 2u, 0u},
                                      {second + 6u, 2u, 3u, 0u}};
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x800000u, .timing = timing, .count = 8u};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2SoundSourcePair pair =
        Lufia2SoundReadSourcePair(&memory, state.data_bank, state.direct_page, state.y);
    BeginFixedSpanOpcode(&clock);
    assert(pair.complete && clock.index == 8u && !clock.remaining);
    state.accumulator = (uint16_t)((state.accumulator & 0xff00u) | pair.last_byte);
    state.y = pair.next;
    state.negative = (state.y & 0x8000u) != 0u;
    state.zero = 0u;
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(8u, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(sound_source_pairs[operation].finish);
}

#endif

#if defined(LUFIA2_HAVE_NATIVE_SOUND_POLLS) || defined(LUFIA2_HAVE_NATIVE_SOUND_UPLOAD_STEPS) ||   \
    defined(LUFIA2_HAVE_NATIVE_SOUND_HANDSHAKE_STEPS) ||                                           \
    defined(LUFIA2_HAVE_NATIVE_SOUND_TRANSFER_OPCODES)
#if defined(LUFIA2_HAVE_NATIVE_SOUND_BEGIN_PAYLOAD)
void Lufia2SoundBeginPayloadHook(CpuState *cpu, uint32_t entry);
#endif
bool Lufia2SoundTimingHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
#if defined(LUFIA2_HAVE_NATIVE_SOUND_BEGIN_PAYLOAD)
    if (pc == 0x809945u && hook == Lufia2SoundBeginPayloadHook)
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_SOUND_SOURCE_CLOCK)
    if (Lufia2SoundSourceHookOwned(pc, hook))
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_SOUND_TRANSFER_OPCODES)
    if (hook == Lufia2SoundTransferOpcodeHook)
        return pc >> 16 == 0x80u && ActorBridgeSoundOpcode((uint16_t)pc) != NULL;
#endif
#if defined(LUFIA2_HAVE_NATIVE_SOUND_UPLOAD_STEPS)
    if (hook == Lufia2SoundUploadHook) {
        for (unsigned i = 0u; i < sizeof sound_upload_entries / sizeof *sound_upload_entries; ++i)
            if (pc == sound_upload_entries[i])
                return true;
    }
#endif
#if defined(LUFIA2_HAVE_NATIVE_SOUND_POLLS)
#if defined(LUFIA2_HAVE_NATIVE_SOUND_POLL_RUNS)
    if (hook == Lufia2SoundPollRunHook) {
#else
    if (hook == Lufia2SoundPollHook) {
#endif
        for (unsigned i = 0u; i < sizeof sound_poll_entries / sizeof *sound_poll_entries; ++i)
            if (pc == sound_poll_entries[i])
                return true;
    }
#endif
#if defined(LUFIA2_HAVE_NATIVE_SOUND_HANDSHAKE_STEPS)
    if (hook == Lufia2SoundBranchHook) {
        for (unsigned i = 0u; i < sizeof sound_branch_entries / sizeof *sound_branch_entries; ++i)
            if (pc == sound_branch_entries[i])
                return true;
    }
    if (hook == Lufia2BootSoundHook) {
        for (unsigned i = 0u; i < sizeof boot_sound_entries / sizeof *boot_sound_entries; ++i)
            if (pc == boot_sound_entries[i])
                return true;
    }
#endif
    return false;
}

#if defined(LUFIA2_HAVE_NATIVE_SOUND_UPLOAD_STEPS)
static bool ActorBridgeSoundGroupSupported(const CpuState *cpu, uint32_t entry) {
    if (cpu != &g_cpu || !Lufia2DecompFrameReturnCpuReady())
        return false;
    uint32_t finish;
    switch (entry) {
    case 0x809969u:
        finish = 0x80997du;
        break;
    case 0x80997du:
    case 0x809988u:
    case 0x80998bu:
        finish = 0x809997u;
        break;
    case 0x80999du:
        finish = 0x8099aeu;
        break;
    case 0x809c23u:
        finish = 0x809c36u;
        break;
    case 0x809c2bu:
        finish = 0x809c30u;
        break;
    case 0x809c35u:
    case 0x809c36u:
    case 0x809c3bu:
        finish = 0x809c40u;
        break;
    case 0x809c49u:
        finish = 0x809c69u;
        break;
    default:
        return false;
    }
#if defined(LUFIA2_HAVE_NATIVE_SOUND_TRANSFER_OPCODES)
    const InterpPreOpcodeHook owner = Lufia2SoundTransferOpcodeHook;
#else
    InterpPreOpcodeHook owner = Lufia2SoundUploadHook;
#if defined(LUFIA2_HAVE_NATIVE_SOUND_HANDSHAKE_STEPS)
    if (entry >= 0x809c00u)
        owner = Lufia2BootSoundHook;
#endif
#endif
    /* Every supported group fits within 32 original instructions. */
    return Lufia2DecompFrameOwnedSpanBudget(entry, entry + 1u, owner) >= 32u &&
           Lufia2DecompFrameRangeAllows(entry, finish, Lufia2SoundTimingHookOwned);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_SOUND_PAYLOAD_PAIR)
#include "sound_clock_barrier.h"

typedef struct SoundPayloadClock {
    FixedSpanClock *span;
#if defined(LUFIA2_HAVE_SOUND_CLOCK_BARRIERS)
    Lufia2SoundClockBarrier barrier;
    Cart *cart;
    const uint8_t *rom;
    unsigned fetch_speed;
#endif
    bool enabled;
} SoundPayloadClock;

static bool SoundPayloadClockPrepare(SoundPayloadClock *clock, unsigned budget) {
#if defined(LUFIA2_HAVE_SOUND_CLOCK_BARRIERS)
    clock->enabled = Lufia2DecompSoundClockBegin(clock->span->cpu, budget, &clock->barrier);
    if (clock->enabled) {
        clock->cart = g_snes->cart;
        clock->rom = clock->cart->rom;
        clock->fetch_speed = cpu_region_speed(0x809969u);
    }
#else
    (void)budget;
    clock->enabled = false;
#endif
    return clock->enabled;
}

static void SoundPayloadClockClose(SoundPayloadClock *clock) {
#if defined(LUFIA2_HAVE_SOUND_CLOCK_BARRIERS)
    if (clock->enabled)
        Lufia2DecompSoundClockEnd(&clock->barrier);
#else
    (void)clock;
#endif
}

#if defined(LUFIA2_HAVE_SOUND_CLOCK_BARRIERS)
static inline void SoundPayloadClockFetch(SoundPayloadClock *clock) {
    FixedSpanClock *span = clock->span;
    if (!clock->barrier.enabled) {
        FetchFixedSpanOpcode(span);
        return;
    }
    /* The admitted group fixes bank 80, ROM bounds and observers. Its only
     * device accesses are APU ports, so mapping and ROM speed remain fixed. */
    const FixedSpanOpcode *timing = span->timing + span->index;
    const uint32_t last = timing->pc + timing->fetched - 1u;
    span->cpu->open_bus = clock->rom[last & 0x7fffu];
    clock->cart->cpuBusAddress = 0x800000u | last;
    span->fetch_master += (uint64_t)timing->fetched * clock->fetch_speed;
    span->remaining = timing->data_bytes;
}

static void SoundPayloadClockFinish(SoundPayloadClock *clock) {
    FixedSpanClock *span = clock->span;
    const FixedSpanOpcode *timing = span->timing + span->index;
    const unsigned internal = timing->cycles - timing->fetched - timing->data_bytes;
    if (span->progress && span->index < 32u)
        span->progress_mask |= 1u << span->index;
    Lufia2DecompSoundClockAccount(&clock->barrier, timing->cycles,
                                  span->fetch_master + span->data_master + internal * 6u,
                                  span->progress);
    ++span->index;
    span->data_master = 0u;
    span->fetch_master = 0u;
    span->progress = false;
}

static bool SoundPayloadClockPureMemory(uint32_t address) {
    const uint8_t bank = (uint8_t)(address >> 16);
    const uint16_t offset = (uint16_t)address;
    return bank == 0x7eu || bank == 0x7fu ||
           ((bank & 0x7fu) < 0x40u && (offset < 0x2000u || offset >= 0x8000u));
}

static void SoundPayloadClockBeforeAccess(SoundPayloadClock *clock, uint32_t address) {
    if (SoundPayloadClockPureMemory(address))
        return;
    const uint8_t bank = (uint8_t)(address >> 16);
    const uint16_t offset = (uint16_t)address;
    if ((bank & 0x7fu) < 0x40u && offset >= 0x2140u && offset <= 0x2143u)
        Lufia2DecompSoundClockBarrier(&clock->barrier);
    else
        Lufia2DecompSoundClockEnd(&clock->barrier);
}

static void SoundPayloadClockFinishAccess(SoundPayloadClock *clock, uint32_t address,
                                          bool progress) {
    FixedSpanClock *span = clock->span;
    span->data_master += cpu_region_speed(address);
    span->progress |= progress;
    if (!--span->remaining)
        SoundPayloadClockFinish(clock);
}
#endif

static void SoundPayloadClockBegin(SoundPayloadClock *clock) {
#if defined(LUFIA2_HAVE_SOUND_CLOCK_BARRIERS)
    if (clock->enabled) {
        FixedSpanClock *span = clock->span;
        while (!span->remaining && span->index < span->count) {
            SoundPayloadClockFetch(clock);
            if (!span->remaining)
                SoundPayloadClockFinish(clock);
        }
        return;
    }
#endif
    BeginFixedSpanOpcode(clock->span);
}

static uint8_t SoundPayloadClockRead(void *context, uint32_t address) {
    SoundPayloadClock *clock = context;
#if defined(LUFIA2_HAVE_SOUND_CLOCK_BARRIERS)
    if (clock->enabled) {
        SoundPayloadClockBegin(clock);
        assert(clock->span->remaining);
        SoundPayloadClockBeforeAccess(clock, address);
        bool progress = false;
        const uint8_t value = Lufia2DecompSoundClockRead(&clock->barrier, address, &progress);
        SoundPayloadClockFinishAccess(clock, address, progress);
        return value;
    }
#endif
    return FixedSpanRead(clock->span, address);
}

static void SoundPayloadClockWrite(void *context, uint32_t address, uint8_t value) {
    SoundPayloadClock *clock = context;
#if defined(LUFIA2_HAVE_SOUND_CLOCK_BARRIERS)
    if (clock->enabled) {
        SoundPayloadClockBegin(clock);
        assert(clock->span->remaining);
        SoundPayloadClockBeforeAccess(clock, address);
        bool progress = false;
        Lufia2DecompSoundClockWrite(&clock->barrier, address, value, &progress);
        SoundPayloadClockFinishAccess(clock, address, progress);
        return;
    }
#endif
    FixedSpanWrite(clock->span, address, value);
}

enum { SOUND_PAYLOAD_PAIR_MASTER_BUDGET = 576u, SOUND_PAYLOAD_HANDSHAKE_MASTER_BUDGET = 768u };

static bool SoundPayloadWindowSupported(const CpuState *cpu, uint32_t entry, unsigned budget) {
    if (Lufia2RuntimeTimingWindowSupported(cpu, entry, 0x1fffu, budget))
        return true;
#if defined(LUFIA2_HAVE_BEAM_HOLD_QUERY) || defined(SNESRECOMP_PLATFORM_BEAM_HOLD_QUERY)
    /* Per-opcode clocks still walk the beam. Only ordinary line boundaries
     * may occur here; HDMA, VBlank and field transitions keep the old route. */
    if (!g_snes || !g_snes->apu || !g_snes->dma || !g_snes->hdmaBeamOff ||
        g_snes->dma->hdmaPendingInit || g_snes->vPos >= 262u || g_snes->vPos == 224u ||
        g_snes->vPos == 261u || !budget || budget >= LUFIA2_SCANLINE_CLOCKS ||
        cpu->master_cycles > UINT64_MAX - budget || snesrecomp_beam_hold_active())
        return false;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    if (phase >= LUFIA2_SCANLINE_CLOCKS || current != cpu->master_cycles)
        return false;
    return Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1fffu, true,
                                                LUFIA2_SCANLINE_CLOCKS - 1u, budget);
#else
    return false;
#endif
}

typedef struct SoundPayloadGroupResult {
    uint32_t next_pc;
    unsigned opcodes;
    unsigned progress_mask;
    unsigned budget;
} SoundPayloadGroupResult;

static bool RunSoundPayloadGroup(CpuState *cpu, uint32_t entry, unsigned limit,
                                 SoundPayloadGroupResult *result) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) ||                                   \
    (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    (void)cpu;
    (void)entry;
    (void)limit;
    (void)result;
    return false;
#else
    if (cpu != &g_cpu || entry != 0x809969u || cpu->PB != 0x80u || cpu->m_flag != 1u ||
        cpu->x_flag || cpu->D || cpu->_flag_D || cpu->Y > 0xfffdu ||
        !SoundSourceMemory(cpu->DB, cpu->Y) || !Lufia2DecompFrameReturnCpuReady() || !g_snes ||
        g_snes->vPos >= 262u || cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - SOUND_PAYLOAD_PAIR_MASTER_BUDGET ||
        !SoundPayloadWindowSupported(cpu, entry, SOUND_PAYLOAD_PAIR_MASTER_BUDGET))
        return false;
    unsigned opcode_budget =
        Lufia2DecompFrameSpanBudget(entry, entry + 1u, Lufia2SoundTransferOpcodeHook);
    if (limit && opcode_budget > limit)
        opcode_budget = limit;
    const Cart *cart = g_snes->cart;
    if (!cart || cart->type != CART_LOROM || !cart->rom || cart->romSize < 0x1997u ||
        cart->superfx || cart->cx4 || cart->dsp1 || cart->sdd1 || cart->sa1 ||
        opcode_budget < 17u ||
        !Lufia2DecompFrameRangeAllows(entry, 0x809997u, Lufia2SoundTimingHookOwned))
        return false;
    bool handshake = false;
#if defined(LUFIA2_HAVE_NATIVE_SOUND_POLLS) && defined(LUFIA2_HAVE_NATIVE_SOUND_HANDSHAKE_STEPS)
    handshake = opcode_budget >= 27u && cart->romSize >= 0x19aeu &&
                cpu->master_cycles <= UINT64_MAX - SOUND_PAYLOAD_HANDSHAKE_MASTER_BUDGET &&
                SoundPayloadWindowSupported(cpu, entry, SOUND_PAYLOAD_HANDSHAKE_MASTER_BUDGET) &&
                Lufia2DecompFrameRangeAllows(0x809997u, 0x8099aeu, Lufia2SoundTimingHookOwned);
#endif
    FixedSpanOpcode timing[] = {
        {0x9969u, 2u, 3u, 1u}, {0x996bu, 4u, 5u, 1u},
        {0x996fu, 2u, 3u, 1u}, {0x9971u, 4u, 5u, 1u},
        {0x9975u, 2u, 3u, 1u}, {0x9977u, 2u, 2u, 0u},
        {0x9979u, 4u, 5u, 1u}, {0x997du, 3u, (uint8_t)(4u + (cpu->Y >= 0x100u)), 1u},
        {0x9980u, 2u, 3u, 1u}, {0x9982u, 1u, 2u, 0u},
        {0x9983u, 2u, 3u, 0u}, {0x9988u, 3u, (uint8_t)(4u + (cpu->Y + 1u >= 0x100u)), 1u},
        {0x998bu, 2u, 3u, 1u}, {0x998du, 1u, 2u, 0u},
        {0x998eu, 2u, 3u, 0u}, {0x9993u, 2u, 3u, 1u},
        {0x9995u, 2u, 2u, 0u}, {0x9997u, 4u, 5u, 1u},
        {0x999bu, 2u, 2u, 0u}, {0x999du, 2u, 5u, 2u},
        {0x999fu, 2u, 5u, 2u}, {0x99a1u, 3u, 3u, 0u},
        {0x99a4u, 1u, 2u, 0u}, {0x99a5u, 1u, 2u, 0u},
        {0x99a6u, 2u, 2u, 0u}, {0x99a8u, 2u, 2u, 0u},
        {0x99aau, 4u, 5u, 1u}};
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x800000u, .timing = timing, .count = 17u};
    SoundPayloadClock payload_clock = {.span = &clock};
    const bool clocked =
        SoundPayloadClockPrepare(&payload_clock, handshake ? SOUND_PAYLOAD_HANDSHAKE_MASTER_BUDGET
                                                           : SOUND_PAYLOAD_PAIR_MASTER_BUDGET);
    const Lufia2Memory memory =
        clocked ? (Lufia2Memory){SoundPayloadClockRead, SoundPayloadClockWrite, &payload_clock,
                                 NULL, NULL}
                : (Lufia2Memory){FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult sent = Lufia2SoundUploadStep(&memory, &state, entry);
    assert(sent.pc == 0x80997du);
    const Lufia2ExecutionResult prefetched = Lufia2SoundUploadStep(&memory, &state, sent.pc);
    SoundPayloadClockBegin(&payload_clock);
    assert(prefetched.pc == 0x809997u && clock.index == 17u && !clock.remaining);
    uint32_t next = prefetched.pc;
#if defined(LUFIA2_HAVE_NATIVE_SOUND_POLLS) && defined(LUFIA2_HAVE_NATIVE_SOUND_HANDSHAKE_STEPS)
    if (handshake) {
        clock.count = 18u;
        const Lufia2ExecutionResult compared = Lufia2SoundPollStep(&memory, &state, next);
        assert(compared.pc == 0x80999bu && clock.index == 18u);
        timing[18].cycles += !state.zero;
        clock.count = 19u;
        SoundPayloadClockBegin(&payload_clock);
        next = Lufia2SoundPollBranchTarget(compared.pc, state.zero, state.overflow);
        if (next == 0x80999du) {
            const bool more = state.x >= 3u;
            timing[24].cycles += more;
            clock.count = more ? 25u : 27u;
            next = Lufia2SoundUploadStep(&memory, &state, next).pc;
            SoundPayloadClockBegin(&payload_clock);
            assert(next == (more ? 0x809969u : 0x8099aeu));
        }
        assert(clock.index == clock.count && !clock.remaining);
    }
#else
    (void)handshake;
#endif
    SoundPayloadClockClose(&payload_clock);
    Lufia2BridgeStoreCpuState(cpu, &state);
    result->next_pc = next;
    result->opcodes = clock.count;
    result->progress_mask = clock.progress_mask;
    result->budget = opcode_budget;
    return true;
#endif
}

#if defined(LUFIA2_HAVE_NATIVE_OPCODE_WINDOW_CONTEXT)
static unsigned SoundPayloadLastProgress(unsigned mask) {
    unsigned position = 0u;
    while (mask) {
        ++position;
        mask >>= 1u;
    }
    return position;
}
#endif

static bool ActorBridgeSoundPayloadPair(CpuState *cpu, uint32_t entry) {
    SoundPayloadGroupResult group;
    if (!RunSoundPayloadGroup(cpu, entry, 0u, &group))
        return false;
    unsigned retired = group.opcodes;
    unsigned last_progress = 0u;
#if defined(LUFIA2_HAVE_NATIVE_OPCODE_WINDOW_CONTEXT)
    if (group.next_pc == entry && group.opcodes == 25u && Lufia2DecompOpcodeWindowReady()) {
        const unsigned budget = group.budget;
        last_progress = SoundPayloadLastProgress(group.progress_mask);
        while (group.next_pc == entry && group.opcodes == 25u && budget - retired >= 27u) {
            SoundPayloadGroupResult next;
            if (!RunSoundPayloadGroup(cpu, entry, budget - retired, &next))
                break;
            const unsigned progress = SoundPayloadLastProgress(next.progress_mask);
            if (progress)
                last_progress = retired + progress;
            retired += next.opcodes;
            group = next;
        }
    }
#endif
    if (retired == group.opcodes)
        Lufia2DecompFrameReturnComplete(group.opcodes, group.progress_mask);
    else
        Lufia2DecompFrameReturnCompleteSpan(retired, last_progress);
    interp_bridge_pre_opcode_redirect(group.next_pc);
    return true;
}
#endif
#if defined(LUFIA2_HAVE_NATIVE_SOUND_BEGIN_PAYLOAD)
enum { SOUND_BEGIN_MASTER_BUDGET = 192u };

typedef struct SoundBeginClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[5];
} SoundBeginClock;

static uint8_t SoundBeginRead(void *context, uint32_t address) {
    SoundBeginClock *clock = context;
    const uint8_t value = FixedSpanRead(&clock->span, address);
    assert(address == 0x002142u && clock->span.index == 3u);
    const bool ready = value == 0xffu;
    clock->timing[3].cycles = ready ? 2u : 3u;
    clock->span.count = ready ? 5u : 4u;
    return value;
}

static void SoundBeginWrite(void *context, uint32_t address, uint8_t value) {
    SoundBeginClock *clock = context;
    FixedSpanWrite(&clock->span, address, value);
}

static bool SoundBeginSupported(const CpuState *cpu, uint32_t entry) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) ||                                   \
    (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    (void)cpu;
    (void)entry;
    return false;
#else
    if (cpu != &g_cpu || entry != 0x809945u || cpu->PB != 0x80u || cpu->m_flag != 1u ||
        cpu->x_flag || cpu->D || cpu->_flag_D || !Lufia2DecompFrameReturnCpuReady() || !g_snes ||
        g_snes->vPos >= 262u || cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - SOUND_BEGIN_MASTER_BUDGET ||
        !Lufia2RuntimeTimingWindowSupported(cpu, entry, 0x1fffu, SOUND_BEGIN_MASTER_BUDGET))
        return false;
    const Cart *cart = g_snes->cart;
    if (!cart || cart->type != CART_LOROM || !cart->rom || cart->romSize < 0x1953u ||
        cart->superfx || cart->cx4 || cart->dsp1 || cart->sdd1 || cart->sa1)
        return false;
    return Lufia2DecompFrameSpanBudget(entry, entry + 1u, Lufia2SoundBeginPayloadHook) >= 5u &&
           Lufia2DecompFrameRangeAllows(entry, 0x809953u, Lufia2SoundTimingHookOwned);
#endif
}

void Lufia2SoundBeginPayloadHook(CpuState *cpu, uint32_t entry) {
    if (!SoundBeginSupported(cpu, entry))
        return;
    SoundBeginClock clock = {.span = {.cpu = cpu, .bank = 0x800000u, .count = 5u},
                             .timing = {{0x9945u, 2u, 2u, 0u},
                                        {0x9947u, 4u, 5u, 1u},
                                        {0x994bu, 4u, 5u, 1u},
                                        {0x994fu, 2u, 2u, 0u},
                                        {0x9951u, 2u, 3u, 1u}}};
    clock.span.timing = clock.timing;
    const Lufia2Memory memory = {SoundBeginRead, SoundBeginWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2SoundBeginPayloadStep(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock.span);
    assert(clock.span.index == clock.span.count && !clock.span.remaining);
    assert(result.pc == 0x80994bu || result.pc == 0x809953u);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.span.count, clock.span.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif
#endif
#endif

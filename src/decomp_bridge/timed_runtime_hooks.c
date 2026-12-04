#include "timed_runtime_hooks.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#include <string.h>
#include "common_cpu_infra.h"
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "frame_return_timing.h"
#include "lufia2/decomp.h"
#include "lufia2/field.h"
#include "native_opcode_window.h"
#include "native_wait.h"
#include "snes/dma.h"
#include "snes/snes.h"
#include "snesrecomp_platform/beam_clock.h"

#if defined(LUFIA2_HAVE_NATIVE_SELECT_RESUMPTIONS)
#include "select_resume_timing.h"
#endif

extern Snes *g_snes;
static bool ActorBridgeFrameReturnSupported(const CpuState *cpu, uint32_t entry) {
    unsigned stack_limit = 0x1ff8u;
#if defined(LUFIA2_HAVE_NATIVE_SELECT_RESUMPTIONS)
    const bool selection = entry == 0x868333u || entry == 0x868352u ||
                           entry == 0x8682fcu;
    if (selection && (cpu->DB != 0x7eu || cpu->D || cpu->_flag_D || cpu->x_flag))
        return false;
#else
    const bool selection = false;
#endif
    if (entry != 0x8293ccu && entry != 0x868b52u && entry != 0x869756u &&
        entry != 0x868b6fu && !selection)
        return false;
    if (entry == 0x868b6fu) {
        stack_limit = 0x1ff7u;
        if (cpu->x_flag)
            return false;
    }
    return Lufia2BridgeTimedStepWindowSupported(cpu, entry, stack_limit,
                                         entry == 0x869756u, 800u, 256u);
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
    if (!ActorBridgeFrameReturnSupported(cpu, entry))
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

bool Lufia2DecompFrameRestoreHookOwned(
    uint32_t pc, void (*hook)(CpuState *, uint32_t)) {
    return (pc == 0x8293ccu || pc == 0x868b52u || pc == 0x868b6fu || pc == 0x869756u) &&
        hook == Lufia2FrameReturnHook;
}

#if defined(LUFIA2_HAVE_NATIVE_SELECT_RESUMPTIONS)
typedef struct ActorBridgeSelectResumeBus {
    CpuState *cpu;
    unsigned progress_mask;
} ActorBridgeSelectResumeBus;

static uint8_t ActorBridgeSelectResumeRead(void *context, uint32_t address) {
    ActorBridgeSelectResumeBus *bus = context;
    bool progress = false;
    const uint8_t value = Lufia2DecompFrameReturnReadByte(bus->cpu, address, &progress);
    if (progress)
        bus->progress_mask |= 1u;
    return value;
}

static void ActorBridgeSelectResumeWrite(void *context, uint32_t address,
                                          uint8_t value) {
    ActorBridgeSelectResumeBus *bus = context;
    bool progress = false;
    Lufia2DecompFrameReturnWriteByte(bus->cpu, address, value, &progress);
    if (progress)
        bus->progress_mask |= 1u << 3u;
}

void Lufia2SelectResumeHook(CpuState *cpu, uint32_t entry) {
    if (!ActorBridgeFrameReturnSupported(cpu, entry))
        return;
    ActorBridgeSelectResumeBus bus = {cpu, 0u};
    const Lufia2Memory memory = {ActorBridgeSelectResumeRead,
                                 ActorBridgeSelectResumeWrite, &bus, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result =
        Lufia2SelectScreenStepResumption(&memory, &state, entry);
    if (result.flow != LUFIA2_EXECUTION_BOUNDARY || result.pc == entry)
        return;
    const Lufia2SelectResumeSchedule schedule =
        Lufia2SelectResumeScheduleFor(entry, result.pc);
    const unsigned fetch_speed = cpu_region_speed(entry);
    Lufia2BridgeStoreCpuState(cpu, &state);
    for (unsigned step = 0; step < schedule.count; ++step) {
        const Lufia2SelectResumeOpcode opcode = schedule.opcodes[step];
        Lufia2DecompFrameReturnAccountOpcode(
            cpu, opcode.cycles, Lufia2SelectResumeMasterClocks(opcode, fetch_speed),
            (bus.progress_mask & (1u << step)) != 0u);
    }
    Lufia2DecompFrameReturnComplete(schedule.count, bus.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
bool Lufia2DecompSelectResumeHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return (pc == 0x868333u || pc == 0x868352u || pc == 0x8682fcu) && hook == Lufia2SelectResumeHook;
}

#endif

#if defined(LUFIA2_HAVE_NATIVE_SOUND_POLLS)
static const uint32_t sound_poll_entries[] = {
    0x80994bu, 0x809997u, 0x8098f7u, 0x80980du, 0x809868u,
    0x809a0fu, 0x809a17u, 0x809a26u, 0x809a2cu, 0x809399u,
    0x8093a1u, 0x809c18u, 0x809c30u, 0x809c40u, 0x809c69u
};

const unsigned lufia2_sound_poll_hook_count = sizeof sound_poll_entries / sizeof sound_poll_entries[0];

uint32_t Lufia2SoundPollHookEntry(unsigned index) {
    return sound_poll_entries[index];
}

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
    const uint8_t value =
        Lufia2DecompFrameReturnReadByte(bus->cpu, address, &progress);
    if (progress)
        bus->progress_mask = 1u;
    return value;
}

void Lufia2SoundPollHook(CpuState *cpu, uint32_t entry) {
    if (!g_snes || !g_snes->apu ||
        cpu->m_flag != (entry != 0x809c18u))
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
#if defined(LUFIA2_HAVE_NATIVE_MENU_RECTANGLE_STEPS)
#include "lufia2/menu_rectangle.h"
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_SAVE_STEPS)
#include "lufia2/frame_wait.h"
#endif
#if defined(LUFIA2_HAVE_NATIVE_MENU_CURSOR_POLL)
#include "lufia2/menu_input_phase.h"
#endif
static const uint32_t sound_upload_entries[] = {0x809969u, 0x80997du, 0x809988u,
                                                0x80998bu, 0x80999du};

const unsigned lufia2_sound_upload_hook_count = sizeof sound_upload_entries / sizeof sound_upload_entries[0];

uint32_t Lufia2SoundUploadHookEntry(unsigned index) {
    return sound_upload_entries[index];
}

typedef struct ActorTimedOpcode {
    uint16_t pc;
    uint8_t fetched;
    uint8_t cycles;
    uint8_t direct;
    uint8_t indexed;
    uint8_t branch;
} ActorTimedOpcode;

static const ActorTimedOpcode sound_upload_opcodes[] = {
    {0x9969u, 2u, 3u, 1u, 0u, 0u}, {0x996bu, 4u, 5u, 0u, 0u, 0u},
    {0x996fu, 2u, 3u, 1u, 0u, 0u}, {0x9971u, 4u, 5u, 0u, 0u, 0u},
    {0x9975u, 2u, 3u, 1u, 0u, 0u}, {0x9977u, 2u, 2u, 0u, 0u, 0u},
    {0x9979u, 4u, 5u, 0u, 0u, 0u}, {0x997du, 3u, 4u, 0u, 1u, 0u},
    {0x9980u, 2u, 3u, 1u, 0u, 0u}, {0x9982u, 1u, 2u, 0u, 0u, 0u},
    {0x9983u, 2u, 2u, 0u, 0u, 1u}, {0x9988u, 3u, 4u, 0u, 1u, 0u},
    {0x998bu, 2u, 3u, 1u, 0u, 0u}, {0x998du, 1u, 2u, 0u, 0u, 0u},
    {0x998eu, 2u, 2u, 0u, 0u, 1u}, {0x9993u, 2u, 3u, 1u, 0u, 0u},
    {0x9995u, 2u, 2u, 0u, 0u, 0u}, {0x999du, 2u, 5u, 1u, 0u, 0u},
    {0x999fu, 2u, 5u, 1u, 0u, 0u}, {0x99a1u, 3u, 3u, 0u, 0u, 0u},
    {0x99a4u, 1u, 2u, 0u, 0u, 0u}, {0x99a5u, 1u, 2u, 0u, 0u, 0u},
    {0x99a6u, 2u, 2u, 0u, 0u, 1u}, {0x99a8u, 2u, 2u, 0u, 0u, 0u},
    {0x99aau, 4u, 5u, 0u, 0u, 0u}, {0x9c23u, 2u, 6u, 1u, 0u, 0u},
    {0x9c25u, 1u, 2u, 0u, 0u, 0u}, {0x9c26u, 1u, 3u, 0u, 0u, 0u},
    {0x9c27u, 2u, 2u, 0u, 0u, 0u}, {0x9c29u, 2u, 3u, 0u, 0u, 0u},
    {0x9c2bu, 1u, 3u, 0u, 0u, 0u}, {0x9c2cu, 2u, 6u, 1u, 0u, 0u},
    {0x9c2eu, 1u, 2u, 0u, 0u, 0u}, {0x9c2fu, 1u, 3u, 0u, 0u, 0u},
    {0x9c35u, 1u, 2u, 0u, 0u, 0u}, {0x9c36u, 2u, 3u, 0u, 0u, 0u},
    {0x9c38u, 3u, 5u, 0u, 0u, 0u}, {0x9c3bu, 2u, 3u, 0u, 0u, 0u},
    {0x9c3du, 1u, 2u, 0u, 0u, 0u}, {0x9c3eu, 2u, 2u, 0u, 0u, 1u},
    {0x9c49u, 1u, 3u, 0u, 0u, 0u}, {0x9c4au, 2u, 3u, 0u, 0u, 0u},
    {0x9c4cu, 2u, 7u, 1u, 0u, 0u}, {0x9c4eu, 1u, 2u, 0u, 0u, 0u},
    {0x9c4fu, 1u, 2u, 0u, 0u, 0u}, {0x9c50u, 1u, 2u, 0u, 0u, 0u},
    {0x9c51u, 2u, 7u, 1u, 0u, 0u}, {0x9c53u, 1u, 2u, 0u, 0u, 0u},
    {0x9c54u, 1u, 2u, 0u, 0u, 0u}, {0x9c55u, 3u, 5u, 0u, 0u, 0u},
    {0x9c58u, 2u, 3u, 0u, 0u, 0u}, {0x9c5au, 3u, 3u, 0u, 0u, 0u},
    {0x9c5du, 2u, 2u, 0u, 0u, 0u}, {0x9c5fu, 1u, 2u, 0u, 0u, 0u},
    {0x9c60u, 3u, 4u, 0u, 0u, 0u}, {0x9c63u, 2u, 2u, 0u, 0u, 0u},
    {0x9c65u, 1u, 4u, 0u, 0u, 0u}, {0x9c66u, 3u, 4u, 0u, 0u, 0u}};

const unsigned lufia2_sound_transfer_hook_count = sizeof sound_upload_opcodes / sizeof sound_upload_opcodes[0];

uint32_t Lufia2SoundTransferHookEntry(unsigned index) {
    return 0x800000u | sound_upload_opcodes[index].pc;
}

typedef struct ActorTimedBus {
    CpuState *cpu;
    const ActorTimedOpcode *opcode;
    uint64_t master;
    unsigned transfers;
    unsigned cycles;
    unsigned count;
    unsigned progress_mask;
    uint16_t word_value;
    unsigned word_start;
    bool word_bank_wrap;
    bool progress;
} ActorTimedBus;

static void ActorBridgeTimedFinish(ActorTimedBus *bus, uint32_t next) {
    if (!bus->opcode)
        return;
    const ActorTimedOpcode *op = bus->opcode;
    const unsigned cycles =
        bus->cycles +
        (op->branch && (uint16_t)next != (uint16_t)(op->pc + op->fetched));
    const uint64_t master =
        bus->master + (cycles > bus->transfers ? (cycles - bus->transfers) * 6u : 0u);
    if (bus->progress)
        bus->progress_mask |= 1u << bus->count;
    Lufia2DecompFrameReturnAccountOpcode(bus->cpu, cycles, master, bus->progress);
    ++bus->count;
    bus->opcode = NULL;
}

static uint8_t ActorBridgeTimedRead(void *context, uint32_t address) {
    ActorTimedBus *bus = context;
    bool progress = false;
    bus->master += cpu_region_speed(address);
    const unsigned transfer = bus->transfers++;
    uint8_t value;
    if (bus->word_start && transfer == bus->word_start) {
        bus->word_value = Lufia2DecompFrameReturnReadWord(
            bus->cpu, address,
            (address + 1u) & (bus->word_bank_wrap ? 0xffffu : 0xffffffu), &progress);
        value = (uint8_t)bus->word_value;
    } else if (bus->word_start && transfer == bus->word_start + 1u) {
        value = (uint8_t)(bus->word_value >> 8);
    } else {
        value = Lufia2DecompFrameReturnReadByte(bus->cpu, address, &progress);
    }
    bus->progress |= progress;
    return value;
}

static void ActorBridgeTimedWrite(void *context, uint32_t address, uint8_t value) {
    ActorTimedBus *bus = context;
    bool progress = false;
    bus->master += cpu_region_speed(address);
    const unsigned transfer = bus->transfers++;
    const bool wide_port =
        bus->opcode && (bus->opcode->pc == 0x9c38u || bus->opcode->pc == 0x9c55u);
    if (wide_port && transfer == bus->opcode->fetched) {
        bus->word_value = value;
    } else if (wide_port) {
        const uint16_t word = bus->word_value | (uint16_t)value << 8;
        Lufia2DecompFrameReturnWriteWord(bus->cpu, address - 1u, address, word,
                                         &progress);
    } else {
        Lufia2DecompFrameReturnWriteByte(bus->cpu, address, value, &progress);
    }
    bus->progress |= progress;
}

static const ActorTimedOpcode *ActorBridgeSoundOpcode(uint16_t pc) {
    static uint8_t slots[2][256];
    static bool indexed;
    const unsigned count = sizeof sound_upload_opcodes / sizeof sound_upload_opcodes[0];
    _Static_assert(sizeof sound_upload_opcodes / sizeof sound_upload_opcodes[0] < 256u,
                   "sound opcode index must fit its slot representation");
    if (!indexed) {
        for (unsigned i = 0; i < count; ++i) {
            const unsigned page = sound_upload_opcodes[i].pc >> 8;
            if (page != 0x99u && page != 0x9cu) continue;
            uint8_t *slot = &slots[page == 0x9cu][sound_upload_opcodes[i].pc & 255u];
            if (!*slot) *slot = (uint8_t)(i + 1u);
        }
        indexed = true;
    }
    const unsigned page = pc >> 8;
    if (page == 0x99u || page == 0x9cu) {
        const unsigned slot = slots[page == 0x9cu][pc & 255u];
        if (slot) return sound_upload_opcodes + slot - 1u;
    }
    /* An additional metadata page remains correct before its index is added. */
    for (unsigned i = 0; i < count; ++i)
        if (sound_upload_opcodes[i].pc == pc) return sound_upload_opcodes + i;
    return NULL;
}
static void ActorBridgeTimedFetch(ActorTimedBus *bus,uint32_t pc,unsigned fetched) {
    if(Lufia2DecompPollFetchOpcode(bus->cpu,pc,fetched)) {
        bus->master=(uint64_t)fetched*cpu_region_speed(pc);
        bus->transfers=fetched;
    } else for(unsigned byte=0;byte<fetched;++byte)
        (void)ActorBridgeTimedRead(bus,pc+byte);
}
static void ActorBridgeSoundUploadCheckpoint(void *context, Lufia2CpuState *state,
                                             uint32_t pc) {
    ActorTimedBus *bus = context;
    ActorBridgeTimedFinish(bus, pc);
    Lufia2BridgeStoreCpuState(bus->cpu, state);
    const ActorTimedOpcode *op = ActorBridgeSoundOpcode((uint16_t)pc);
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
    ActorBridgeTimedFetch(bus,pc,op->fetched);
}

enum {
    SOUND_TRANSFER_BUS_CLOCKS = 12,
    SOUND_TRANSFER_REFRESH_CLOCKS = 40,
    SOUND_TRANSFER_SCANLINE_CLOCKS = 1364,
    SOUND_TRANSFER_HDMA_POSITION = 1024
};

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
    return fetched * cpu_region_speed(entry) +
           (cycles - fetched) * SOUND_TRANSFER_BUS_CLOCKS +
           SOUND_TRANSFER_REFRESH_CLOCKS;
}

bool Lufia2RuntimeTimingWindowSupported(const CpuState *cpu, uint32_t entry,
                                            unsigned stack_limit, unsigned budget) {
    if (!g_snes || !g_snes->apu || !budget)
        return false;
    uint64_t refresh_phase, refresh_clock;
    snes_refresh_state_get(&refresh_phase, &refresh_clock);
    if (refresh_phase >= SOUND_TRANSFER_SCANLINE_CLOCKS ||
        (refresh_clock && refresh_clock != cpu->master_cycles))
        return false;
    const bool beam_hdma = !g_snes->hdmaBeamOff && g_snes->vPos < 225u &&
                           Lufia2BridgeHdmaMayTransfer();
    const unsigned fence = beam_hdma ? SOUND_TRANSFER_HDMA_POSITION
                                    : SOUND_TRANSFER_SCANLINE_CLOCKS;
    if (budget >= fence)
        return false;
    return Lufia2BridgeTimedStepWindowSupported(cpu, entry, stack_limit, true,
                                               fence - budget - 1u, budget);
}

static bool ActorBridgeSingleOpcodeSupported(const CpuState *cpu, uint32_t entry,
                                             unsigned budget) {
    if (Lufia2RuntimeTimingWindowSupported(cpu, entry, 0x1fffu, budget))
        return true;
    if (!g_snes || !g_snes->apu ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - budget)
        return false;
    if (!g_snes->hdmaBeamOff &&
        (((entry >> 12) != 0x809u && entry != 0x808084u && entry != 0x808086u) ||
         Lufia2BridgeHdmaMayTransfer()))
        return false;
    uint64_t refresh_phase, refresh_clock;
    snes_refresh_state_get(&refresh_phase, &refresh_clock);
    if (refresh_phase >= SOUND_TRANSFER_SCANLINE_CLOCKS ||
        (refresh_clock && refresh_clock != cpu->master_cycles))
        return false;
    return Lufia2BridgeTimedStepWindowSupported(
        cpu, entry, 0x1fffu, true, SOUND_TRANSFER_SCANLINE_CLOCKS - 1u, 1u);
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
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || \
    (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    (void)cpu;
    (void)entry;
    return false;
#else
    const bool more = cpu->X >= 3u;
    const FixedSpanOpcode timing[] = {
        {0x999du, 2u, 5u, 2u}, {0x999fu, 2u, 5u, 2u},
        {0x99a1u, 3u, 3u, 0u}, {0x99a4u, 1u, 2u, 0u},
        {0x99a5u, 1u, 2u, 0u}, {0x99a6u, 2u, (uint8_t)(2u + more), 0u},
        {0x99a8u, 2u, 2u, 0u}, {0x99aau, 4u, 5u, 1u}
    };
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x800000u,
        .timing = timing, .count = more ? 6u : 8u};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2SoundUploadStep(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock);
    assert(result.pc == (more ? 0x809969u : 0x8099aeu) &&
           clock.index == clock.count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
    return true;
#endif
}

static void ActorBridgeRunSoundUpload(CpuState *cpu, uint32_t entry) {
    if (entry == 0x80999du && ActorBridgeSoundPayloadProgress(cpu, entry))
        return;
    ActorTimedBus bus = {0};
    bus.cpu = cpu;
    const Lufia2Memory memory = {ActorBridgeTimedRead, ActorBridgeTimedWrite, &bus,
                                 ActorBridgeSoundUploadCheckpoint, &bus};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2SoundUploadStep(&memory, &state, entry);
    if (result.flow != LUFIA2_EXECUTION_BOUNDARY || result.pc == entry)
        return;
    ActorBridgeTimedFinish(&bus, result.pc);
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

const unsigned lufia2_sound_branch_hook_count = sizeof sound_branch_entries / sizeof sound_branch_entries[0];

uint32_t Lufia2SoundBranchHookEntry(unsigned index) {
    return sound_branch_entries[index];
}
static const uint32_t boot_sound_entries[] = {0x809c23u, 0x809c2bu, 0x809c35u,
                                              0x809c36u, 0x809c3bu, 0x809c49u};

const unsigned lufia2_boot_sound_hook_count = sizeof boot_sound_entries / sizeof boot_sound_entries[0];

uint32_t Lufia2BootSoundHookEntry(unsigned index) {
    return boot_sound_entries[index];
}

void Lufia2SoundBranchHook(CpuState *cpu, uint32_t entry) {
    const uint32_t next =
        Lufia2SoundPollBranchTarget(entry, cpu->_flag_Z, cpu->_flag_V);
    const unsigned budget =
        2u * cpu_region_speed(entry) + 6u + SOUND_TRANSFER_REFRESH_CLOCKS;
    if (next == entry || !ActorBridgeSingleOpcodeSupported(cpu, entry, budget))
        return;
    bool progress = false;
    (void)Lufia2DecompFrameReturnReadByte(cpu, entry, &progress);
    (void)Lufia2DecompFrameReturnReadByte(cpu, entry + 1u, &progress);
    const unsigned taken = next != entry + 2u;
    Lufia2DecompFrameReturnAccountOpcode(
        cpu, 2u + taken, 2u * cpu_region_speed(entry) + taken * 6u, false);
    Lufia2DecompFrameReturnComplete(1u, 0u);
    interp_bridge_pre_opcode_redirect(next);
}
static void ActorBridgeRunBootSound(CpuState *cpu, uint32_t entry) {
    ActorTimedBus bus = {0};
    bus.cpu = cpu;
    const Lufia2Memory memory = {ActorBridgeTimedRead, ActorBridgeTimedWrite, &bus,
                                 ActorBridgeSoundUploadCheckpoint, &bus};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result =
        Lufia2BootSoundTransferStep(&memory, &state, entry);
    if (result.flow != LUFIA2_EXECUTION_BOUNDARY || result.pc == entry)
        return;
    ActorBridgeTimedFinish(&bus, result.pc);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(bus.count, bus.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}

void Lufia2BootSoundHook(CpuState *cpu, uint32_t entry) {
    if (cpu->m_flag != (entry != 0x809c3bu) ||
        !ActorBridgeSoundTransferSupported(cpu, entry))
        return;
    ActorBridgeRunBootSound(cpu, entry);
}
#endif
#if defined(LUFIA2_HAVE_NATIVE_SOUND_POLL_RUNS) ||                                     \
    defined(LUFIA2_HAVE_NATIVE_FRAME_POLL_RUNS)
typedef struct ActorPollRun {
    ActorTimedBus bus;
    ActorTimedOpcode poll;
    ActorTimedOpcode branch;
    uint32_t entry;
    bool opcode_fetch;
} ActorPollRun;

static bool ActorBridgePollRunSupported(const CpuState *cpu, uint32_t entry,
                                        unsigned last_position) {
    if (!g_snes || !g_snes->apu ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1fffu, true,
                                             last_position, 128u))
        return false;
    if (last_position > 1240u && g_snes->hPos > 1240u) {
        uint64_t phase, charged;
        snes_refresh_state_get(&phase, &charged);
        if (cpu != &g_cpu || g_snes->vPos >= 262u ||
            phase >= 1364u || charged != cpu->master_cycles)
            return false;
    }
    if (!g_snes->hdmaBeamOff && g_snes->vPos < 225u && g_snes->hPos >= 896u &&
        Lufia2BridgeHdmaMayTransfer())
        return false;
    return true;
}

static void ActorBridgePollRunCheckpoint(void *context, Lufia2CpuState *state,
                                         uint32_t pc) {
    ActorPollRun *run = context;
    ActorTimedBus *bus = &run->bus;
    ActorBridgeTimedFinish(bus, pc);
    /* The admitted read/branch iteration changes semantic registers only
     * between its poll and branch checkpoints. At entry they were just loaded
     * or retired at the preceding branch; clock accounting changes no flags. */
    if (pc != run->entry || !bus->count) Lufia2BridgeStoreCpuState(bus->cpu, state);
    const ActorTimedOpcode *op = pc == run->entry ? &run->poll : &run->branch;
    bus->opcode = op;
    bus->word_start =
        op == &run->poll && !state->accumulator_is_8_bit ? op->fetched : 0u;
    bus->word_bank_wrap = false;
    bus->master = 0u;
    bus->transfers = 0u;
    bus->progress = false;
    bus->cycles = op->cycles;
    if (run->opcode_fetch &&
        Lufia2DecompPollFetchOpcode(bus->cpu, pc, op->fetched)) {
        /* The admitted ROM span cannot cross its constant-speed bank window. */
        bus->master = (uint64_t)op->fetched * cpu_region_speed(pc);
        bus->transfers = op->fetched;
    } else {
        for (unsigned byte = 0u; byte < op->fetched; ++byte)
            (void)ActorBridgeTimedRead(bus, pc + byte);
    }
}

typedef Lufia2ExecutionResult (*ActorPollIteration)(const Lufia2Memory *,
                                                    Lufia2CpuState *, uint32_t);

static bool ActorBridgePollRun(CpuState *cpu, uint32_t entry,
                               ActorPollIteration iteration, unsigned fetched, bool opcode_fetch,
                               bool (*owned)(uint32_t, InterpPreOpcodeHook),
                               unsigned last_position) {
    if (!ActorBridgePollRunSupported(cpu, entry, last_position) ||
        (owned && !Lufia2DecompFrameRangeAllows(entry, entry + fetched + 2u, owned)))
        return false;
    ActorPollRun run = {0};
    run.entry = entry;
    run.opcode_fetch = opcode_fetch;
    run.bus.cpu = cpu;
    run.poll = (ActorTimedOpcode){(uint16_t)entry,
                                  (uint8_t)fetched,
                                  (uint8_t)(fetched + (cpu->m_flag ? 1u : 2u)),
                                  0u,
                                  0u,
                                  0u};
    run.branch = (ActorTimedOpcode){(uint16_t)(entry + fetched), 2u, 2u, 0u, 0u, 1u};
    const Lufia2Memory memory = {ActorBridgeTimedRead, NULL, &run.bus,
                                 ActorBridgePollRunCheckpoint, &run};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    uint32_t next = entry;
    do {
        const Lufia2ExecutionResult result = iteration(&memory, &state, entry);
        if (result.flow != LUFIA2_EXECUTION_BOUNDARY || !run.bus.opcode)
            break;
        ActorBridgeTimedFinish(&run.bus, result.pc);
        next = result.pc;
        /* The branch checkpoint already published these exact registers;
         * the semantic branch/return and its clock retirement do not edit them. */
    } while (next == entry && run.bus.count < 16u &&
             ActorBridgePollRunSupported(cpu, entry, last_position));
    if (!run.bus.count)
        return false;
    Lufia2DecompFrameReturnComplete(run.bus.count, run.bus.progress_mask);
    interp_bridge_pre_opcode_redirect(next);
    return true;
}
#if defined(LUFIA2_FIELD_TRANSITION_POLL_API)
void Lufia2TransitionPollHook(CpuState *cpu, uint32_t entry);

#if defined(LUFIA2_HAVE_NATIVE_SCENE_WAITS)
bool Lufia2DecompMapTransitionPollHookOwned(uint32_t pc, void (*hook)(CpuState *, uint32_t)) {
    return pc == 0x8385afu && hook == Lufia2TransitionPollHook;
}

static const uint32_t scene_wait_pcs[] = {0x8eb2bdu, 0x8eb2c0u, 0x8eb2e6u, 0x8eb2e9u};

const unsigned lufia2_scene_wait_hook_count = sizeof scene_wait_pcs / sizeof scene_wait_pcs[0];

uint32_t Lufia2SceneWaitHookEntry(unsigned index) {
    return scene_wait_pcs[index];
}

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
    ActorBridgePollRun(cpu, entry, Lufia2FieldTransitionPollIteration,
                       3u, true, Lufia2TransitionPollHookOwned, 1264u);
}
#endif
#if defined(LUFIA2_HAVE_NATIVE_SOUND_POLL_RUNS)
void Lufia2SoundPollRunHook(CpuState *cpu, uint32_t entry);

static bool ActorBridgeSoundPollHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
#if defined(LUFIA2_HAVE_NATIVE_SOUND_HANDSHAKE_STEPS)
    if (hook == Lufia2SoundBranchHook)
        return Lufia2SoundPollBranchTarget(pc, 0u, 0u) != pc;
#endif
    if (hook != Lufia2SoundPollRunHook)
        return false;
    switch (pc) {
    case 0x80994bu: case 0x809997u: case 0x8098f7u: case 0x80980du:
    case 0x809868u: case 0x809a0fu: case 0x809a17u: case 0x809a26u:
    case 0x809a2cu: case 0x809399u: case 0x8093a1u: case 0x809c18u:
    case 0x809c30u: case 0x809c40u: case 0x809c69u:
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
                            data * SOUND_TRANSFER_BUS_CLOCKS +
                            SOUND_TRANSFER_REFRESH_CLOCKS;
    if (!ActorBridgeSingleOpcodeSupported(cpu, entry, budget))
        return;
    ActorTimedBus bus = {0};
    const ActorTimedOpcode opcode = {
        (uint16_t)entry, (uint8_t)fetched, (uint8_t)(fetched + data), 0u, 0u, 0u};
    bus.cpu = cpu;
    bus.opcode = &opcode;
    bus.cycles = opcode.cycles;
    bus.word_start = cpu->m_flag ? 0u : fetched;
    for (unsigned byte = 0u; byte < fetched; ++byte)
        (void)ActorBridgeTimedRead(&bus, entry + byte);
    const Lufia2Memory memory = {ActorBridgeTimedRead, NULL, &bus, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2SoundPollStep(&memory, &state, entry);
    ActorBridgeTimedFinish(&bus, result.pc);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(1u, bus.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}

void Lufia2SoundPollRunHook(CpuState *cpu, uint32_t entry) {
    if (cpu->m_flag != (entry != 0x809c18u))
        return;
    const bool absolute = entry == 0x8098f7u || entry == 0x809c18u ||
                          entry == 0x809c30u || entry == 0x809c40u ||
                          entry == 0x809c69u;
    const unsigned fetched = absolute ? 3u : 4u;
    if (!ActorBridgePollRun(cpu, entry, Lufia2SoundPollIteration, fetched, true,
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
    const ActorTimedOpcode *opcode = ActorBridgeSoundOpcode((uint16_t)entry);
    const bool wide = entry == 0x809c38u || entry == 0x809c3bu ||
                      (entry >= 0x809c4cu && entry <= 0x809c58u);
    if (!opcode || entry >> 16 != 0x80u || cpu->m_flag != !wide ||
        cpu->x_flag || cpu->D || cpu->_flag_D)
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
    const unsigned cycles = opcode->cycles + opcode->branch +
                            (opcode->indexed && cpu->Y >= 0x100u);
    const unsigned budget = cycles * SOUND_TRANSFER_BUS_CLOCKS +
                            SOUND_TRANSFER_REFRESH_CLOCKS;
    if (!ActorBridgeSingleOpcodeSupported(cpu, entry, budget))
        return;
    ActorTimedBus bus = {0};
    bus.cpu = cpu;
    const Lufia2Memory memory = {ActorBridgeTimedRead, ActorBridgeTimedWrite,
                                 &bus, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    ActorBridgeSoundUploadCheckpoint(&bus, &state, entry);
    const Lufia2ExecutionResult result = entry >= 0x809c00u
        ? Lufia2BootSoundOpcodeStep(&memory, &state, entry)
        : Lufia2SoundUploadOpcodeStep(&memory, &state, entry);
    ActorBridgeTimedFinish(&bus, result.pc);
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
} sound_source_pairs[] = {
    {0x809953u, 0x995eu, 0x809969u},
    {0x809815u, 0x9823u, 0x809831u},
    {0x809848u, 0x9856u, 0x809864u}
};

const unsigned lufia2_sound_source_hook_count = sizeof sound_source_pairs / sizeof sound_source_pairs[0];

uint32_t Lufia2SoundSourceHookEntry(unsigned index) {
    return sound_source_pairs[index].first;
}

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
    if (operation == sizeof sound_source_pairs / sizeof *sound_source_pairs ||
        cpu != &g_cpu || cpu->m_flag != 1u || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->Y > 0xfffdu || !SoundSourceMemory(cpu->DB, cpu->Y) ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - 256u ||
        !Lufia2RuntimeTimingWindowSupported(cpu, entry, 0x1fffu, 256u) ||
        !g_snes->cart || g_snes->cart->type != CART_LOROM ||
        !g_snes->cart->rom || g_snes->cart->romSize < 0x1969u ||
        Lufia2DecompFrameOwnedSpanBudget(entry, entry + 1u,
            Lufia2SoundSourcePairHook) < 8u ||
        !Lufia2DecompFrameRangeAllows(entry, sound_source_pairs[operation].finish,
            Lufia2SoundSourceHookOwned))
        return;
    const uint16_t first = (uint16_t)entry;
    const uint16_t second = sound_source_pairs[operation].second;
    const FixedSpanOpcode timing[] = {
        {first, 3u, (uint8_t)(4u + (cpu->Y >= 0x100u)), 1u},
        {first + 3u, 2u, 3u, 1u}, {first + 5u, 1u, 2u, 0u},
        {first + 6u, 2u, 3u, 0u},
        {second, 3u, (uint8_t)(4u + (cpu->Y + 1u >= 0x100u)), 1u},
        {second + 3u, 2u, 3u, 1u}, {second + 5u, 1u, 2u, 0u},
        {second + 6u, 2u, 3u, 0u}
    };
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x800000u,
        .timing = timing, .count = 8u};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2SoundSourcePair pair = Lufia2SoundReadSourcePair(
        &memory, state.data_bank, state.direct_page, state.y);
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

#if defined(LUFIA2_HAVE_NATIVE_SOUND_POLLS) || defined(LUFIA2_HAVE_NATIVE_SOUND_UPLOAD_STEPS) || \
    defined(LUFIA2_HAVE_NATIVE_SOUND_HANDSHAKE_STEPS) || defined(LUFIA2_HAVE_NATIVE_SOUND_TRANSFER_OPCODES)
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
    case 0x809969u: finish = 0x80997du; break;
    case 0x80997du: case 0x809988u: case 0x80998bu:
        finish = 0x809997u; break;
    case 0x80999du: finish = 0x8099aeu; break;
    case 0x809c23u: finish = 0x809c36u; break;
    case 0x809c2bu: finish = 0x809c30u; break;
    case 0x809c35u: case 0x809c36u: case 0x809c3bu:
        finish = 0x809c40u; break;
    case 0x809c49u: finish = 0x809c69u; break;
    default: return false;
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
    clock->enabled = Lufia2DecompSoundClockBegin(
        clock->span->cpu, budget, &clock->barrier);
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
        span->fetch_master + span->data_master + internal * 6u, span->progress);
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

static void SoundPayloadClockBeforeAccess(SoundPayloadClock *clock,
    uint32_t address) {
    if (SoundPayloadClockPureMemory(address))
        return;
    const uint8_t bank = (uint8_t)(address >> 16);
    const uint16_t offset = (uint16_t)address;
    if ((bank & 0x7fu) < 0x40u && offset >= 0x2140u && offset <= 0x2143u)
        Lufia2DecompSoundClockBarrier(&clock->barrier);
    else
        Lufia2DecompSoundClockEnd(&clock->barrier);
}

static void SoundPayloadClockFinishAccess(SoundPayloadClock *clock,
    uint32_t address, bool progress) {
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
        const uint8_t value = Lufia2DecompSoundClockRead(
            &clock->barrier, address, &progress);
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


enum {
    SOUND_PAYLOAD_PAIR_MASTER_BUDGET = 576u,
    SOUND_PAYLOAD_HANDSHAKE_MASTER_BUDGET = 768u
};

static bool SoundPayloadWindowSupported(const CpuState *cpu, uint32_t entry,
                                        unsigned budget) {
    if (Lufia2RuntimeTimingWindowSupported(cpu, entry, 0x1fffu, budget))
        return true;
#if defined(LUFIA2_HAVE_BEAM_HOLD_QUERY) || defined(SNESRECOMP_PLATFORM_BEAM_HOLD_QUERY)
    /* Per-opcode clocks still walk the beam. Only ordinary line boundaries
     * may occur here; HDMA, VBlank and field transitions keep the old route. */
    if (!g_snes || !g_snes->apu || !g_snes->dma || !g_snes->hdmaBeamOff ||
        g_snes->dma->hdmaPendingInit || g_snes->vPos >= 262u ||
        g_snes->vPos == 224u || g_snes->vPos == 261u ||
        !budget || budget >= SOUND_TRANSFER_SCANLINE_CLOCKS ||
        cpu->master_cycles > UINT64_MAX - budget || snesrecomp_beam_hold_active())
        return false;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    if (phase >= SOUND_TRANSFER_SCANLINE_CLOCKS || current != cpu->master_cycles)
        return false;
    return Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1fffu, true,
        SOUND_TRANSFER_SCANLINE_CLOCKS - 1u, budget);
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

static bool RunSoundPayloadGroup(CpuState *cpu, uint32_t entry,
    unsigned limit, SoundPayloadGroupResult *result) {
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || \
    (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    (void)cpu;
    (void)entry;
    (void)limit;
    (void)result;
    return false;
#else
    if (cpu != &g_cpu || entry != 0x809969u || cpu->PB != 0x80u ||
        cpu->m_flag != 1u || cpu->x_flag || cpu->D || cpu->_flag_D ||
        cpu->Y > 0xfffdu || !SoundSourceMemory(cpu->DB, cpu->Y) ||
        !Lufia2DecompFrameReturnCpuReady() || !g_snes || g_snes->vPos >= 262u ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - SOUND_PAYLOAD_PAIR_MASTER_BUDGET ||
        !SoundPayloadWindowSupported(cpu, entry, SOUND_PAYLOAD_PAIR_MASTER_BUDGET))
        return false;
    unsigned opcode_budget = Lufia2DecompFrameSpanBudget(
        entry, entry + 1u, Lufia2SoundTransferOpcodeHook);
    if (limit && opcode_budget > limit)
        opcode_budget = limit;
    const Cart *cart = g_snes->cart;
    if (!cart || cart->type != CART_LOROM || !cart->rom || cart->romSize < 0x1997u ||
        cart->superfx || cart->cx4 || cart->dsp1 || cart->sdd1 || cart->sa1 ||
        opcode_budget < 17u ||
        !Lufia2DecompFrameRangeAllows(entry, 0x809997u, Lufia2SoundTimingHookOwned))
        return false;
    bool handshake = false;
#if defined(LUFIA2_HAVE_NATIVE_SOUND_POLLS) && \
    defined(LUFIA2_HAVE_NATIVE_SOUND_HANDSHAKE_STEPS)
    handshake = opcode_budget >= 27u && cart->romSize >= 0x19aeu &&
        cpu->master_cycles <= UINT64_MAX - SOUND_PAYLOAD_HANDSHAKE_MASTER_BUDGET &&
        SoundPayloadWindowSupported(cpu, entry, SOUND_PAYLOAD_HANDSHAKE_MASTER_BUDGET) &&
        Lufia2DecompFrameRangeAllows(0x809997u, 0x8099aeu, Lufia2SoundTimingHookOwned);
#endif
    FixedSpanOpcode timing[] = {
        {0x9969u, 2u, 3u, 1u}, {0x996bu, 4u, 5u, 1u},
        {0x996fu, 2u, 3u, 1u}, {0x9971u, 4u, 5u, 1u},
        {0x9975u, 2u, 3u, 1u}, {0x9977u, 2u, 2u, 0u},
        {0x9979u, 4u, 5u, 1u},
        {0x997du, 3u, (uint8_t)(4u + (cpu->Y >= 0x100u)), 1u},
        {0x9980u, 2u, 3u, 1u}, {0x9982u, 1u, 2u, 0u},
        {0x9983u, 2u, 3u, 0u},
        {0x9988u, 3u, (uint8_t)(4u + (cpu->Y + 1u >= 0x100u)), 1u},
        {0x998bu, 2u, 3u, 1u}, {0x998du, 1u, 2u, 0u},
        {0x998eu, 2u, 3u, 0u}, {0x9993u, 2u, 3u, 1u},
        {0x9995u, 2u, 2u, 0u},
        {0x9997u, 4u, 5u, 1u}, {0x999bu, 2u, 2u, 0u},
        {0x999du, 2u, 5u, 2u}, {0x999fu, 2u, 5u, 2u},
        {0x99a1u, 3u, 3u, 0u}, {0x99a4u, 1u, 2u, 0u},
        {0x99a5u, 1u, 2u, 0u}, {0x99a6u, 2u, 2u, 0u},
        {0x99a8u, 2u, 2u, 0u}, {0x99aau, 4u, 5u, 1u}
    };
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x800000u,
        .timing = timing, .count = 17u};
    SoundPayloadClock payload_clock = {.span = &clock};
    const bool clocked = SoundPayloadClockPrepare(&payload_clock,
        handshake ? SOUND_PAYLOAD_HANDSHAKE_MASTER_BUDGET : SOUND_PAYLOAD_PAIR_MASTER_BUDGET);
    const Lufia2Memory memory = clocked
        ? (Lufia2Memory){SoundPayloadClockRead, SoundPayloadClockWrite,
            &payload_clock, NULL, NULL}
        : (Lufia2Memory){FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult sent = Lufia2SoundUploadStep(&memory, &state, entry);
    assert(sent.pc == 0x80997du);
    const Lufia2ExecutionResult prefetched = Lufia2SoundUploadStep(
        &memory, &state, sent.pc);
    SoundPayloadClockBegin(&payload_clock);
    assert(prefetched.pc == 0x809997u && clock.index == 17u && !clock.remaining);
    uint32_t next = prefetched.pc;
#if defined(LUFIA2_HAVE_NATIVE_SOUND_POLLS) && \
    defined(LUFIA2_HAVE_NATIVE_SOUND_HANDSHAKE_STEPS)
    if (handshake) {
        clock.count = 18u;
        const Lufia2ExecutionResult compared = Lufia2SoundPollStep(
            &memory, &state, next);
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
    if (group.next_pc == entry && group.opcodes == 25u &&
        Lufia2DecompOpcodeWindowReady()) {
        const unsigned budget = group.budget;
        last_progress = SoundPayloadLastProgress(group.progress_mask);
        while (group.next_pc == entry && group.opcodes == 25u &&
               budget - retired >= 27u) {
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
#if defined(SNES_COSIM) || defined(SNESRECOMP_INTERP_PROFILE) || \
    (defined(SNESRECOMP_REVERSE_DEBUG) && SNESRECOMP_REVERSE_DEBUG)
    (void)cpu;
    (void)entry;
    return false;
#else
    if (cpu != &g_cpu || entry != 0x809945u || cpu->PB != 0x80u ||
        cpu->m_flag != 1u || cpu->x_flag || cpu->D || cpu->_flag_D ||
        !Lufia2DecompFrameReturnCpuReady() || !g_snes || g_snes->vPos >= 262u ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - SOUND_BEGIN_MASTER_BUDGET ||
        !Lufia2RuntimeTimingWindowSupported(cpu, entry, 0x1fffu, SOUND_BEGIN_MASTER_BUDGET))
        return false;
    const Cart *cart = g_snes->cart;
    if (!cart || cart->type != CART_LOROM || !cart->rom || cart->romSize < 0x1953u ||
        cart->superfx || cart->cx4 || cart->dsp1 || cart->sdd1 || cart->sa1)
        return false;
    return Lufia2DecompFrameSpanBudget(entry, entry + 1u,
               Lufia2SoundBeginPayloadHook) >= 5u &&
        Lufia2DecompFrameRangeAllows(entry, 0x809953u, Lufia2SoundTimingHookOwned);
#endif
}

void Lufia2SoundBeginPayloadHook(CpuState *cpu, uint32_t entry) {
    if (!SoundBeginSupported(cpu, entry))
        return;
    SoundBeginClock clock = {
        .span = {.cpu = cpu, .bank = 0x800000u, .count = 5u},
        .timing = {
            {0x9945u, 2u, 2u, 0u}, {0x9947u, 4u, 5u, 1u},
            {0x994bu, 4u, 5u, 1u}, {0x994fu, 2u, 2u, 0u},
            {0x9951u, 2u, 3u, 1u}
        }
    };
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

#if defined(LUFIA2_HAVE_NATIVE_MENU_CURSOR_POLL)
static const ActorTimedOpcode cursor_poll_opcodes[] = {
    {0x8b0cu, 3u, 5u, 0u, 0u, 0u},
    {0x8b0fu, 1u, 2u, 0u, 0u, 0u}, {0x8b10u, 1u, 2u, 0u, 0u, 0u},
    {0x8b11u, 1u, 2u, 0u, 0u, 0u}, {0x8b12u, 1u, 2u, 0u, 0u, 0u},
    {0x8b13u, 1u, 2u, 0u, 0u, 0u},
    {0x8b14u, 3u, 4u, 0u, 0u, 0u},
    {0x8b17u, 2u, 2u, 0u, 0u, 0u},
    {0x8b19u, 3u, 6u, 0u, 0u, 0u}
};

static void ActorBridgeCursorPollCheckpoint(void *context, Lufia2CpuState *state,
                                            uint32_t pc) {
    ActorTimedBus *bus = context;
    ActorBridgeTimedFinish(bus, pc);
    Lufia2BridgeStoreCpuState(bus->cpu, state);
    const ActorTimedOpcode *opcode = NULL;
    for (unsigned i = 0; i < sizeof cursor_poll_opcodes / sizeof cursor_poll_opcodes[0];
         ++i)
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
        (void)ActorBridgeTimedRead(bus, pc + i);
}

void Lufia2PrepareCursorPollHook(CpuState *cpu, uint32_t entry) {
    if (entry != 0x828b0cu || cpu->m_flag != 1u || cpu->x_flag ||
        !(cpu->DB < 0x40u || cpu->DB == 0x7eu ||
          (cpu->DB >= 0x80u && cpu->DB < 0xc0u)) ||
        !Lufia2RuntimeTimingWindowSupported(cpu, entry, 0x1fffu,
                                         28u * SOUND_TRANSFER_BUS_CLOCKS +
                                         SOUND_TRANSFER_REFRESH_CLOCKS))
        return;
    const uint16_t cursor = cpu->ram[0x14a9u] | (uint16_t)cpu->ram[0x14aau] << 8;
    if ((uint16_t)(cursor - 5u) > 0xffu)
        return;
    ActorTimedBus bus = {0};
    bus.cpu = cpu;
    const Lufia2Memory memory = {ActorBridgeTimedRead, ActorBridgeTimedWrite,
                                 &bus, ActorBridgeCursorPollCheckpoint, &bus};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2MenuPrepareCursorPoll(&memory, &state);
    ActorBridgeTimedFinish(&bus, result.pc);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(bus.count, bus.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
bool Lufia2DecompCursorPollHookOwned(
    uint32_t pc, void (*hook)(CpuState *, uint32_t)) {
    return pc == 0x828b0cu && hook == Lufia2PrepareCursorPollHook;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_FRAME_SAVE_STEPS)
typedef struct ActorFrameSaveEntry {
    uint32_t address;
    uint8_t fetched;
    bool saves_accumulator;
} ActorFrameSaveEntry;

static const ActorFrameSaveEntry frame_save_entries[] = {
    {0x8293c2u, 1u, true}, {0x8293c3u, 1u, false}, {0x8293c4u, 2u, false},
    {0x868b48u, 1u, true}, {0x868b49u, 1u, false}, {0x868b4au, 2u, false},
    {0x86974fu, 1u, true}, {0x809378u, 1u, false}, {0x809379u, 2u, false},
    {0x84a5a8u, 1u, true}, {0x84a5a9u, 1u, false}, {0x84a5aau, 2u, false}
};

const unsigned lufia2_frame_save_hook_count = sizeof frame_save_entries / sizeof frame_save_entries[0];

uint32_t Lufia2FrameSaveHookEntry(unsigned index) {
    return frame_save_entries[index].address;
}

void Lufia2FrameSaveStepHook(CpuState *cpu, uint32_t entry) {
    const ActorFrameSaveEntry *selected = NULL;
    for (unsigned i = 0; i < sizeof frame_save_entries / sizeof frame_save_entries[0];
         ++i)
        if (frame_save_entries[i].address == entry) {
            selected = frame_save_entries + i;
            break;
        }
    if (!selected)
        return;
    const unsigned cycles = 3u + (selected->saves_accumulator && !cpu->m_flag);
    const unsigned budget = cycles * SOUND_TRANSFER_BUS_CLOCKS +
                            SOUND_TRANSFER_REFRESH_CLOCKS;
    if (!ActorBridgeSingleOpcodeSupported(cpu, entry, budget))
        return;
    const ActorTimedOpcode opcode = {
        (uint16_t)entry, selected->fetched, (uint8_t)cycles, 0u, 0u, 0u
    };
    ActorTimedBus bus = {0};
    bus.cpu = cpu;
    bus.opcode = &opcode;
    bus.cycles = cycles;
    for (unsigned i = 0; i < opcode.fetched; ++i)
        (void)ActorBridgeTimedRead(&bus, entry + i);
    const Lufia2Memory memory = {ActorBridgeTimedRead, ActorBridgeTimedWrite,
                                 &bus, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result =
        Lufia2FrameWaitSaveRegistersStep(&memory, &state, entry);
    ActorBridgeTimedFinish(&bus, result.pc);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(1u, bus.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}

bool Lufia2DecompMenuWaitSaveHookOwned(
    uint32_t pc, void (*hook)(CpuState *, uint32_t)) {
    return ((pc >= 0x868b48u && pc <= 0x868b4au) ||
            (pc >= 0x8293c2u && pc <= 0x8293c4u)) && hook == Lufia2FrameSaveStepHook;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_MENU_RECTANGLE_STEPS)
typedef struct ActorMenuRectangleOpcode {
    ActorTimedOpcode timing;
    uint8_t accumulator_8;
} ActorMenuRectangleOpcode;

static const ActorMenuRectangleOpcode menu_rectangle_opcodes[] = {
    {{0x83b5u, 2u, 4u, 0u, 0u, 0u}, 0u},
    {{0x83b7u, 2u, 4u, 0u, 0u, 0u}, 0u},
    {{0x83b9u, 2u, 4u, 0u, 0u, 0u}, 0u},
    {{0x83bbu, 1u, 2u, 0u, 0u, 0u}, 0u},
    {{0x83bcu, 2u, 3u, 0u, 0u, 0u}, 0u},
    {{0x83beu, 2u, 3u, 0u, 0u, 0u}, 1u},
    {{0x83c0u, 1u, 3u, 0u, 0u, 0u}, 1u},
    {{0x83c1u, 2u, 3u, 0u, 0u, 0u}, 1u},
    {{0x83c3u, 2u, 3u, 0u, 0u, 0u}, 1u},
    {{0x83c5u, 1u, 3u, 0u, 0u, 0u}, 0u},
    {{0x83c6u, 2u, 3u, 0u, 0u, 0u}, 0u},
    {{0x83c8u, 2u, 2u, 0u, 0u, 0u}, 1u},
    {{0x83cau, 1u, 3u, 0u, 0u, 0u}, 1u},
    {{0x83cbu, 1u, 4u, 0u, 0u, 0u}, 1u},
    {{0x83ccu, 2u, 3u, 0u, 0u, 0u}, 1u},
    {{0x83ceu, 2u, 4u, 0u, 0u, 0u}, 0u},
    {{0x83d0u, 2u, 4u, 0u, 0u, 0u}, 0u},
    {{0x83d2u, 3u, 7u, 0u, 0u, 0u}, 0u},
    {{0x83d5u, 3u, 7u, 0u, 0u, 0u}, 0u},
    {{0x83d8u, 1u, 2u, 0u, 0u, 0u}, 0u},
    {{0x83d9u, 1u, 2u, 0u, 0u, 0u}, 0u},
    {{0x83dau, 1u, 2u, 0u, 0u, 0u}, 0u},
    {{0x83dbu, 2u, 2u, 0u, 0u, 1u}, 0u},
    {{0x83ddu, 2u, 4u, 0u, 0u, 0u}, 0u},
    {{0x83dfu, 1u, 2u, 0u, 0u, 0u}, 0u},
    {{0x83e0u, 3u, 3u, 0u, 0u, 0u}, 0u},
    {{0x83e3u, 2u, 4u, 0u, 0u, 0u}, 0u},
    {{0x83e5u, 2u, 7u, 0u, 0u, 0u}, 0u},
    {{0x83e7u, 2u, 2u, 0u, 0u, 1u}, 0u},
    {{0x83e9u, 1u, 4u, 0u, 0u, 0u}, 0u},
};

const unsigned lufia2_menu_rectangle_hook_count = sizeof menu_rectangle_opcodes / sizeof menu_rectangle_opcodes[0];

uint32_t Lufia2MenuRectangleHookEntry(unsigned index) {
    return 0x820000u | menu_rectangle_opcodes[index].timing.pc;
}

#if defined(LUFIA2_HAVE_NATIVE_MENU_RECTANGLE_SPANS)
void Lufia2MenuRectangleStepHook(CpuState *cpu, uint32_t entry);
#include "lufia2/menu_rectangle.h"

static unsigned RectangleColumnSpanSize(CpuState *cpu, uint32_t entry) {
    if (entry != 0x8283d2u || cpu->PB != 0x82u || cpu->DB != 0x7eu ||
        cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        !cpu->ram || !cpu->Y || cpu->Y > 32u || (cpu->X & 1u) ||
        (unsigned)cpu->X + 2u * cpu->Y > 0x800u ||
        (cpu->host_return_valid != 0u && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u) ||
        !Lufia2DecompFrameReturnCpuReady() || !g_snes ||
        g_snes->ram != cpu->ram || g_snes->vPos >= 262u ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1fffu, true, 1363u, 1u))
        return 0u;
    const unsigned opcodes = Lufia2DecompFrameOwnedSpanBudget(
        entry, 0x8283ddu, Lufia2MenuRectangleStepHook);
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
    const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u &&
        g_snes->hPos < 1024u ? 1024u : 1364u;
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
        const uint64_t refresh = charged ? (phase + raw) / 1364u * 40u
                                         : 40u * (raw / 1364u + 1u);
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
        cell[5] = (FixedSpanOpcode){0x83dbu, 2u,
            (uint8_t)(column + 1u == cpu->Y ? 2u : 3u), 0u};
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
    for (unsigned i = 0;
         i < sizeof menu_rectangle_opcodes / sizeof menu_rectangle_opcodes[0]; ++i)
        if ((0x820000u | menu_rectangle_opcodes[i].timing.pc) == entry) {
            selected = menu_rectangle_opcodes + i;
            break;
        }
    if (!selected || cpu->m_flag != selected->accumulator_8 || cpu->x_flag ||
        cpu->D || cpu->_flag_D || !g_snes || !g_snes->hdmaBeamOff ||
        cpu->coprocessor_master_cycles != cpu->master_cycles)
        return;
    if ((entry == 0x8283d2u || entry == 0x8283d5u) &&
        (cpu->DB != 0x7eu || cpu->X >= 0x0800u || (cpu->X & 1u)))
        return;
    const ActorTimedOpcode *opcode = &selected->timing;
    const unsigned budget = (opcode->cycles + opcode->branch) *
                                SOUND_TRANSFER_BUS_CLOCKS +
                            SOUND_TRANSFER_REFRESH_CLOCKS;
    if (!ActorBridgeSingleOpcodeSupported(cpu, entry, budget))
        return;
    ActorTimedBus bus = {0};
    bus.cpu = cpu;
    bus.opcode = opcode;
    bus.cycles = opcode->cycles;
    if (entry == 0x8283ceu || entry == 0x8283d0u || entry == 0x8283ddu ||
        entry == 0x8283e5u)
        bus.word_start = opcode->fetched;
    bus.word_bank_wrap = true;
    for (unsigned i = 0; i < opcode->fetched; ++i)
        (void)ActorBridgeTimedRead(&bus, entry + i);
    const Lufia2Memory memory = {ActorBridgeTimedRead, ActorBridgeTimedWrite,
                                 &bus, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result =
        Lufia2MenuClearLayerRectangleStep(&memory, &state, entry);
    ActorBridgeTimedFinish(&bus, result.pc);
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

#if defined(LUFIA2_HAVE_NATIVE_FRAME_POLL_RUNS)
#if defined(LUFIA2_HAVE_NATIVE_BOOT_NMI_WAIT)
#include "boot_nmi_wait.h"

void Lufia2BootNmiWaitHook(CpuState *cpu, uint32_t entry);

bool Lufia2DecompBootNmiWaitHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return hook == Lufia2BootNmiWaitHook &&
           (pc == 0x808084u || pc == 0x808086u);
}

static Lufia2ExecutionResult BootNmiWaitIteration(const Lufia2Memory *memory,
    Lufia2CpuState *cpu, uint32_t entry) {
    const Lufia2ExecutionResult load = Lufia2BootNmiWaitStep(memory, cpu, entry);
    if (load.flow != LUFIA2_EXECUTION_BOUNDARY || load.pc != entry + 2u)
        return load;
    return Lufia2BootNmiWaitStep(memory, cpu, load.pc);
}

void Lufia2BootNmiWaitHook(CpuState *cpu, uint32_t entry) {
    if ((entry != 0x808084u && entry != 0x808086u) || !g_snes ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->m_flag != 1u || cpu->x_flag != 1u || cpu->D || cpu->_flag_D ||
        !Lufia2DecompFrameRangeAllows(entry, entry + 2u,
                                     Lufia2DecompBootNmiWaitHookOwned) ||
        !ActorBridgeSingleOpcodeSupported(cpu, entry, 80u))
        return;
    if (entry == 0x808084u && Lufia2DecompFrameOwnedSpanBudget(
            entry, entry + 4u, Lufia2BootNmiWaitHook) >= 16u &&
        ActorBridgePollRun(cpu, entry,
            BootNmiWaitIteration, 2u, true, Lufia2DecompBootNmiWaitHookOwned, 1240u))
        return;
    const bool branch = entry == 0x808086u;
    const ActorTimedOpcode opcode = {
        (uint16_t)entry, 2u, branch ? 2u : 3u, 0u, 0u, branch};
    ActorTimedBus bus = {0};
    bus.cpu = cpu;
    bus.opcode = &opcode;
    bus.cycles = opcode.cycles;
    for (unsigned byte = 0u; byte < 2u; ++byte)
        (void)ActorBridgeTimedRead(&bus, entry + byte);
    const Lufia2Memory memory = {ActorBridgeTimedRead, NULL, &bus, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2BootNmiWaitStep(&memory, &state, entry);
    ActorBridgeTimedFinish(&bus, result.pc);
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

const unsigned lufia2_frame_poll_hook_count = sizeof frame_poll_entries / sizeof frame_poll_entries[0];

uint32_t Lufia2FramePollHookEntry(unsigned index) {
    return frame_poll_entries[index].address;
}

static bool ActorBridgeFramePollSupported(const CpuState *cpu, uint32_t entry) {
    if (ActorBridgePollRunSupported(cpu, entry, 1240u))
        return true;
    if (!g_snes || !g_snes->hdmaBeamOff ||
        cpu->coprocessor_master_cycles != cpu->master_cycles)
        return false;
    return ActorBridgeSingleOpcodeSupported(
        cpu, entry, 5u * SOUND_TRANSFER_BUS_CLOCKS + SOUND_TRANSFER_REFRESH_CLOCKS);
}

/* Retire the existing semantic CMP/BEQ pair through the same timed bus.
 * Batch host dispatch and qualified pure-ROM fetch pairs. Every data read,
 * opcode clock, refresh charge and APU boundary retains its original order. */
static Lufia2ExecutionResult ActorBridgeFramePollIteration(
    const Lufia2Memory *memory, Lufia2CpuState *state, uint32_t entry) {
    ActorPollIteration step =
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
        ActorBridgePollRunSupported(cpu, entry, 1240u)) {
        ActorBridgePollRun(cpu, entry, ActorBridgeFramePollIteration, 2u, true, NULL, 1240u);
        return;
    }
    const bool read_counter = !branch;
    ActorTimedBus bus = {0};
    const ActorTimedOpcode opcode = {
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
        (void)ActorBridgeTimedRead(&bus, entry + byte);
    const Lufia2Memory memory = {ActorBridgeTimedRead, NULL, &bus, NULL, NULL};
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
    ActorBridgeTimedFinish(&bus, result.pc);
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
#endif

#if defined(LUFIA2_HAVE_NATIVE_RESET_ENTRY)
static const FixedSpanOpcode reset_entry_opcodes[] = {
    {0x8000u, 1u, 2u, 0u}, {0x8001u, 1u, 2u, 0u},
    {0x8002u, 1u, 2u, 0u}, {0x8003u, 1u, 2u, 0u},
    {0x8004u, 2u, 3u, 0u}, {0x8006u, 2u, 2u, 0u},
    {0x8008u, 1u, 3u, 1u}, {0x8009u, 1u, 4u, 1u},
    {0x800au, 2u, 2u, 0u}, {0x800cu, 3u, 4u, 1u},
    {0x800fu, 2u, 3u, 1u}, {0x8011u, 2u, 3u, 1u},
    {0x8013u, 3u, 4u, 1u}, {0x8016u, 3u, 4u, 1u},
    {0x8019u, 3u, 4u, 1u}, {0x801cu, 2u, 3u, 0u},
    {0x801eu, 3u, 3u, 0u}, {0x8021u, 1u, 2u, 0u},
    {0x8022u, 3u, 3u, 0u}, {0x8025u, 1u, 2u, 0u},
    {0x8026u, 2u, 3u, 0u}, {0x8028u, 1u, 2u, 0u},
    {0x8029u, 4u, 5u, 1u}, {0x802du, 2u, 3u, 1u},
    {0x802fu, 2u, 3u, 1u}, {0x8031u, 4u, 4u, 0u}
};

static bool ResetEntryWindow(const CpuState *cpu, uint32_t pc) {
    const unsigned budget = 768u;
    const bool warm = pc == 0x008000u && !cpu->emulation &&
        cpu->host_return_valid == 2u && g_snes && g_snes->inNmi &&
        Lufia2DecompWarmResetActive();
    if ((pc != 0x008000u && pc != 0x808000u) || cpu->PB != pc >> 16 ||
        cpu->emulation > 1u || cpu->m_flag != 1u || cpu->x_flag > 1u ||
        (!warm && !cpu->x_flag) ||
        (cpu->x_flag && (cpu->X > 0xffu || cpu->Y > 0xffu)) ||
        cpu->D || (!warm && cpu->host_return_valid) ||
        cpu->S < 0x100u || cpu->S > 0x1fffu ||
        (cpu->emulation && (cpu->S & 0xff00u) != 0x100u) ||
        !cpu->ram || !g_snes || !g_snes->cart || !g_snes->cart->rom ||
        g_snes->cart->type != CART_LOROM || g_snes->cart->romSize < 0x35u ||
        g_snes->ram != cpu->ram || !g_snes->dma ||
        (!warm && (g_snes->nmiEnabled || g_snes->inNmi ||
                   g_snes->vPos || g_snes->hPos > 256u)) ||
        g_snes->inIrq || g_snes->hIrqEnabled || g_snes->vIrqEnabled ||
        g_snes->beamMasterLast != cpu->master_cycles ||
        g_snes->dma->dmaBusy || g_snes->dma->dmaTimer || g_snes->dma->hdmaPendingInit ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - budget || !Lufia2DecompFrameReturnCpuReady())
        return false;
    for (unsigned i = 0u; i < 8u; ++i)
        if (g_snes->dma->channel[i].dmaActive || (!warm && g_snes->dma->channel[i].hdmaActive))
            return false;
    const uint64_t deadline = Lufia2DecompFrameReturnDeadline();
    if (deadline <= cpu->master_cycles || deadline - cpu->master_cycles < budget)
        return false;
    uint64_t phase, current;
    snes_refresh_state_get(&phase, &current);
    return phase < 1364u && (!current || current == cpu->master_cycles);
}

bool Lufia2RunNativeResetEntry(CpuState *cpu, uint32_t entry, unsigned *progress) {
    if (!ResetEntryWindow(cpu, entry))
        return false;
    const uint8_t emulation = cpu->emulation;
    FixedSpanClock clock = {0};
    clock.cpu = cpu;
    clock.bank = entry & 0xff0000u;
    clock.timing = reset_entry_opcodes;
    clock.count = sizeof reset_entry_opcodes / sizeof reset_entry_opcodes[0];
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2ResetSystem(&memory, &state, emulation);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == 0x808035u);
    Lufia2BridgeStoreCpuState(cpu, &state);
    cpu->PB = state.program_bank;
    cpu->emulation = 0u;
    BeginFixedSpanOpcode(&clock);
    assert(clock.index == clock.count && !clock.remaining);
    *progress = clock.progress_mask;
    return true;
}

void Lufia2ResetEntryHook(CpuState *cpu, uint32_t pc) {
    unsigned progress;
    if (!Lufia2RunNativeResetEntry(cpu, pc, &progress))
        return;
    Lufia2DecompFrameReturnComplete(
        sizeof reset_entry_opcodes / sizeof reset_entry_opcodes[0], progress);
    interp_bridge_pre_opcode_redirect(0x808035u);
}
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
    case 0x05ec85u: return (pc & 0xff0000u) | 0xec8bu;
    case 0x05ec8fu: return (pc & 0xff0000u) | 0xec94u;
    case 0x06925cu: return (pc & 0xff0000u) | 0x9261u;
    case 0x069264u: return (pc & 0xff0000u) | 0x9276u;
    case 0x069288u: return (pc & 0xff0000u) | 0x9290u;
    default: return 0u;
    }
}

bool Lufia2DecompFrameDecisionHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return FrameDecisionHookEnd(pc, hook) != 0u;
}

static unsigned PlanFrameDecision(const CpuState *cpu, uint32_t entry,
    FixedSpanOpcode *timing) {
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
        timing[2] = (FixedSpanOpcode){0x928eu, 2u,
            (cpu->ram[0x1710u] | cpu->ram[0x1711u]) ? 3u : 2u, 0u};
        return 3u;
    default:
        return 0u;
    }
}

void Lufia2FrameDecisionHook(CpuState *cpu, uint32_t entry) {
    const uint32_t end = FrameDecisionHookEnd(entry, Lufia2FrameDecisionHook);
    if (!end || entry < 0x800000u || cpu->D || cpu->_flag_D ||
        cpu->m_flag != 1u || cpu->x_flag ||
        ((entry >> 16) == 0x86u && cpu->DB != 0x86u) ||
        !g_snes || g_snes->vPos >= 262u ||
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
    FixedSpanClock clock = {.cpu = cpu, .bank = entry & 0xff0000u,
        .timing = timing, .count = count};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    Lufia2ExecutionResult result;
    switch (entry) {
    case 0x85ec85u: result = Lufia2BattleCheckSpriteRequest(&memory, &state); break;
    case 0x85ec8fu: result = Lufia2BattleClearSpriteRequest(&memory, &state); break;
    case 0x86925cu: result = Lufia2WorldMapCheckFrameMovement(&memory, &state); break;
    case 0x869264u: result = Lufia2WorldMapCheckFramePosition(&memory, &state); break;
    default: result = Lufia2WorldMapCheckFramePlaneState(&memory, &state); break;
    }
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY);
    assert(clock.index == count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif
#endif

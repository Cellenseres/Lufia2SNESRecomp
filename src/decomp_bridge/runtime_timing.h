#ifndef LUFIA2_RUNTIME_TIMING_H
#define LUFIA2_RUNTIME_TIMING_H

#include <limits.h>
#include "common_cpu_infra.h"
#include "code_fetch.h"
#include "common_rtl.h"
#include "cpu_state.h"
#include "frame_returns.h"
#include "lufia2/decomp.h"
#include "snes/interp_bridge.h"

enum {
    LUFIA2_MAX_BUS_ACCESS_CLOCKS = 12,
    LUFIA2_WRAM_REFRESH_CLOCKS = 40,
    LUFIA2_SCANLINE_CLOCKS = 1364,
    LUFIA2_HDMA_START_POSITION = 1024
};

bool Lufia2RuntimeTimingWindowSupported(const CpuState *cpu, uint32_t entry, unsigned stack_limit,
                                        unsigned budget);
bool Lufia2RuntimeSingleOpcodeSupported(const CpuState *cpu, uint32_t entry, unsigned budget,
                                        bool allow_active_scanline);

typedef Lufia2ExecutionResult (*Lufia2PollIteration)(const Lufia2Memory *, Lufia2CpuState *,
                                                     uint32_t);

bool Lufia2RuntimePollRunSupported(const CpuState *cpu, uint32_t entry, unsigned last_position);
bool Lufia2RuntimePollRun(CpuState *cpu, uint32_t entry, Lufia2PollIteration iteration,
                          unsigned fetched, bool opcode_fetch,
                          bool (*owned)(uint32_t, InterpPreOpcodeHook), unsigned last_position);

static inline uint64_t Lufia2RuntimeBudgetWithRefresh(uint64_t clocks) {
    return clocks + LUFIA2_WRAM_REFRESH_CLOCKS *
        (clocks / (LUFIA2_SCANLINE_CLOCKS - LUFIA2_WRAM_REFRESH_CLOCKS) + 1u);
}

static inline bool Lufia2RuntimeRefreshAligned(const CpuState *cpu) {
    uint64_t phase, clock;
    snes_refresh_state_get(&phase, &clock);
    return phase < LUFIA2_SCANLINE_CLOCKS && (!clock || clock == cpu->master_cycles);
}

static inline bool Lufia2RuntimePlainCartUsesApuFlushEdges(void) {
    return rtl_apu_extended_frame_timing() ||
        !interp_bridge_use_absolute_apu_timeline(rtl_apu_frame_timeline_active(), false, false);
}

typedef struct Lufia2TimedOpcode {
    uint16_t pc;
    uint8_t fetched;
    uint8_t cycles;
    uint8_t direct;
    uint8_t indexed;
    uint8_t branch;
} Lufia2TimedOpcode;

typedef struct Lufia2TimedBus {
    CpuState *cpu;
    const Lufia2TimedOpcode *opcode;
    uint64_t master;
    unsigned transfers;
    unsigned cycles;
    unsigned count;
    unsigned progress_mask;
    uint16_t word_value;
    unsigned word_start;
    bool word_bank_wrap;
    bool progress;
} Lufia2TimedBus;

static inline void Lufia2TimedBusFinish(Lufia2TimedBus *bus, uint32_t next) {
    if (!bus->opcode)
        return;
    const Lufia2TimedOpcode *op = bus->opcode;
    const unsigned cycles =
        bus->cycles + (op->branch && (uint16_t)next != (uint16_t)(op->pc + op->fetched));
    const uint64_t master =
        bus->master + (cycles > bus->transfers ? (cycles - bus->transfers) * 6u : 0u);
    if (bus->progress && bus->count < sizeof bus->progress_mask * CHAR_BIT)
        bus->progress_mask |= 1u << bus->count;
    Lufia2DecompFrameReturnAccountOpcode(bus->cpu, cycles, master, bus->progress);
    ++bus->count;
    bus->opcode = NULL;
}

static inline uint8_t Lufia2TimedBusRead(void *context, uint32_t address) {
    Lufia2TimedBus *bus = context;
    bool progress = false;
    bus->master += cpu_region_speed(address);
    const unsigned transfer = bus->transfers++;
    uint8_t value;
    if (bus->word_start && transfer == bus->word_start) {
        bus->word_value = Lufia2DecompFrameReturnReadWord(
            bus->cpu, address, (address + 1u) & (bus->word_bank_wrap ? 0xffffu : 0xffffffu),
            &progress);
        value = (uint8_t)bus->word_value;
    } else if (bus->word_start && transfer == bus->word_start + 1u) {
        value = (uint8_t)(bus->word_value >> 8);
    } else {
        value = Lufia2DecompFrameReturnReadByte(bus->cpu, address, &progress);
    }
    bus->progress |= progress;
    return value;
}

static inline void Lufia2TimedBusFetch(Lufia2TimedBus *bus, uint32_t pc, unsigned fetched,
                                       bool allow_rom_fetch) {
    if (allow_rom_fetch && Lufia2DecompPollFetchOpcode(bus->cpu, pc, fetched)) {
        bus->master = (uint64_t)fetched * cpu_region_speed(pc);
        bus->transfers = fetched;
    } else {
        Lufia2FetchCode(bus->cpu, pc, fetched);
        bus->master += (uint64_t)fetched * cpu_region_speed(pc);
        bus->transfers += fetched;
    }
}

static inline void Lufia2TimedBusWrite(void *context, uint32_t address, uint8_t value) {
    Lufia2TimedBus *bus = context;
    bool progress = false;
    bus->master += cpu_region_speed(address);
    ++bus->transfers;
    Lufia2DecompFrameReturnWriteByte(bus->cpu, address, value, &progress);
    bus->progress |= progress;
}

#endif

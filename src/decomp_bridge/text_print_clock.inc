#include "lufia2/text_print_steps.h"

_Static_assert(LUFIA2_TEXT_PRINT_MAX_OPCODES <= 32u, "Text print progress mask");

static unsigned PlanTextPrintStep(const CpuState *cpu, uint32_t entry,
                                  FixedSpanOpcode *plan, uint32_t *next) {
    const uint8_t *ram = cpu->ram;
    unsigned count = 0u;
#define PRINT_OPCODE(pc, fetched, cycles, data)                                        \
    (plan[count++] = (FixedSpanOpcode){pc, fetched, cycles, data})
    if (entry == 0x80bd3cu) {
        PRINT_OPCODE(0xbd3cu, 2u, 2u, 0u);
        PRINT_OPCODE(0xbd3eu, 3u, 4u, 1u);
        PRINT_OPCODE(0xbd41u, 2u, 3u, 0u);
        PRINT_OPCODE(0xbd43u, 3u, 5u, 2u);
        PRINT_OPCODE(0xbd46u, 3u, 5u, 2u);
        PRINT_OPCODE(0xbd49u, 1u, 2u, 0u);
        PRINT_OPCODE(0xbd4au, 3u, 3u, 0u);
        PRINT_OPCODE(0xbd4du, 1u, 2u, 0u);
        PRINT_OPCODE(0xbd4eu, 1u, 2u, 0u);
        PRINT_OPCODE(0xbd4fu, 3u, 3u, 0u);
        PRINT_OPCODE(0xbd52u, 3u, 5u, 2u);
        PRINT_OPCODE(0xbd55u, 2u, 3u, 0u);
        PRINT_OPCODE(0xbd57u, 2u, 2u, 0u);
        PRINT_OPCODE(0xbd59u, 3u, 4u, 1u);
        PRINT_OPCODE(0xbd5cu, 3u, 3u, 0u);
        PRINT_OPCODE(0xbd5fu, 3u, 5u, 2u);
        PRINT_OPCODE(0xbd62u, 2u, 2u, 0u);
        PRINT_OPCODE(0xbd64u, 3u, 4u, 1u);
        PRINT_OPCODE(0xbd67u, 2u, 2u, 0u);
        PRINT_OPCODE(0xbd69u, 2u, 3u, 1u);
        *next = 0x80bd6bu;
        return count;
    }
    if (entry == 0x80bd08u) {
        const bool window_busy = (ram[0x09a7u] & 0x02u) != 0u;
        PRINT_OPCODE(0xbd08u, 3u, 4u, 1u);
        PRINT_OPCODE(0xbd0bu, 2u, 2u, 0u);
        PRINT_OPCODE(0xbd0du, 2u, window_busy ? 3u : 2u, 0u);
        bool skip = window_busy;
        if (!skip) {
            const bool full_row = ram[0x1255u] == 0x10u;
            PRINT_OPCODE(0xbd0fu, 3u, 4u, 1u);
            PRINT_OPCODE(0xbd12u, 4u, 5u, 1u);
            PRINT_OPCODE(0xbd16u, 3u, 4u, 1u);
            PRINT_OPCODE(0xbd19u, 2u, 2u, 0u);
            PRINT_OPCODE(0xbd1bu, 2u, full_row ? 3u : 2u, 0u);
            skip = full_row;
        }
        if (!skip) {
            const bool silent = ram[0x1260u] == 0u;
            PRINT_OPCODE(0xbd1du, 3u, 4u, 1u);
            PRINT_OPCODE(0xbd20u, 2u, silent ? 3u : 2u, 0u);
            skip = silent;
        }
        if (!skip) {
            const bool quiet_phase = (ram[0x1d0c0u] ^ 0x01u) == 0u;
            PRINT_OPCODE(0xbd22u, 4u, 5u, 1u);
            PRINT_OPCODE(0xbd26u, 2u, 2u, 0u);
            PRINT_OPCODE(0xbd28u, 4u, 5u, 1u);
            PRINT_OPCODE(0xbd2cu, 2u, quiet_phase ? 3u : 2u, 0u);
            skip = quiet_phase;
            if (!skip) {
                PRINT_OPCODE(0xbd2eu, 3u, 4u, 1u);
                *next = 0x80bd31u;
                return count;
            }
        }
        PRINT_OPCODE(0xbd35u, 3u, 4u, 0u);
        *next = 0x809db0u;
        return count;
    }
    if (entry == 0x80bce4u) {
        const bool window_busy = (ram[0x09a7u] & 0x02u) != 0u;
        PRINT_OPCODE(0xbce4u, 3u, 4u, 1u);
        PRINT_OPCODE(0xbce7u, 2u, 2u, 0u);
        PRINT_OPCODE(0xbce9u, 2u, window_busy ? 3u : 2u, 0u);
        if (!window_busy) {
            const bool row_pending = (ram[0x099cu] & 0x10u) != 0u;
            PRINT_OPCODE(0xbcebu, 2u, 2u, 0u);
            PRINT_OPCODE(0xbcedu, 3u, 6u, 2u);
            PRINT_OPCODE(0xbcf0u, 2u, row_pending ? 2u : 3u, 0u);
            if (row_pending) {
                *next = 0x80bcf2u;
                return count;
            }
        }
    }
    if (entry == 0x80bce4u || entry == 0x80bcf5u) {
        const bool inline_glyph = (ram[0x099bu] & 0x10u) != 0u;
        PRINT_OPCODE(0xbcf5u, 3u, 4u, 1u);
        PRINT_OPCODE(0xbcf8u, 2u, 2u, 0u);
        PRINT_OPCODE(0xbcfau, 2u, inline_glyph ? 2u : 3u, 0u);
        if (!inline_glyph) {
            *next = 0x80bcffu;
            return count;
        }
        PRINT_OPCODE(0xbcfcu, 1u, 2u, 0u);
        PRINT_OPCODE(0xbcfdu, 2u, 3u, 0u);
    }
    PRINT_OPCODE(0xbd02u, 3u, 5u, 2u);
    *next = 0x80bd05u;
#undef PRINT_OPCODE
    return count;
}

typedef struct TextPrintClock {
    FixedSpanClock span;
    uint32_t word_address;
    uint8_t word_byte;
} TextPrintClock;

/* The interpreter moves these operands as one word access. */
static bool TextPrintWordOpcode(uint16_t pc) {
    return pc == 0xbd02u || pc == 0xbd43u || pc == 0xbd46u || pc == 0xbd52u || pc == 0xbd5fu;
}

static uint8_t TextPrintRead(void *context, uint32_t address) {
    TextPrintClock *clock = context;
    FixedSpanClock *bus = &clock->span;
    BeginFixedSpanOpcode(bus);
    assert(bus->remaining);
    if (!TextPrintWordOpcode(bus->timing[bus->index].pc))
        return FixedSpanRead(bus, address);
    bool progress = false;
    uint8_t value;
    if (bus->remaining == 2u) {
        const uint16_t word = Lufia2DecompFrameReturnReadWord(bus->cpu, address,
            (address + 1u) & 0xffffffu, &progress);
        clock->word_address = address;
        clock->word_byte = (uint8_t)(word >> 8);
        value = (uint8_t)word;
    } else {
        assert(address == ((clock->word_address + 1u) & 0xffffffu));
        value = clock->word_byte;
    }
    bus->data_master += cpu_region_speed(address);
    bus->progress |= progress;
    if (!--bus->remaining)
        FinishFixedSpanOpcode(bus);
    return value;
}

static void TextPrintWrite(void *context, uint32_t address, uint8_t value) {
    TextPrintClock *clock = context;
    FixedSpanClock *bus = &clock->span;
    BeginFixedSpanOpcode(bus);
    assert(bus->remaining);
    if (!TextPrintWordOpcode(bus->timing[bus->index].pc)) {
        FixedSpanWrite(bus, address, value);
        return;
    }
    bool progress = false;
    if (bus->remaining == 2u) {
        clock->word_address = address;
        clock->word_byte = value;
    } else {
        assert(address == ((clock->word_address + 1u) & 0xffffffu));
        Lufia2DecompFrameReturnWriteWord(bus->cpu, clock->word_address, address,
            (uint16_t)(clock->word_byte | ((uint16_t)value << 8)), &progress);
    }
    bus->data_master += cpu_region_speed(address);
    bus->progress |= progress;
    if (!--bus->remaining)
        FinishFixedSpanOpcode(bus);
}

static void ActorBridgeTextPrintStep(CpuState *cpu, uint32_t entry) {
    const unsigned reserve = 768u;
    if (!TextPrintStepHookOwned(entry, ActorBridgeTextPrintStep) || cpu != &g_cpu ||
        !cpu->ram || cpu->PB != 0x80u || cpu->D || cpu->_flag_D || cpu->m_flag != 1u ||
        cpu->x_flag || (cpu->DB & 0x7fu) >= 0x40u ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - reserve ||
        !NativeOpcodeWindowTimingSupported(cpu, entry, reserve, 0x1ffdu, false) ||
        g_snes->dma->hdmaPendingInit ||
        (!g_snes->hdmaBeamOff && ActorBridgeHdmaMayTransfer()))
        return;
    const uint32_t fence = entry == 0x80bd3cu ? 0x80bd6bu
                           : entry == 0x80bd08u ? 0x80bd38u
                                                : 0x80bd05u;
    if (!Lufia2DecompFrameRangeAllows(entry, fence, TextPrintStepHookOwned))
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return;
    FixedSpanOpcode timing[LUFIA2_TEXT_PRINT_MAX_OPCODES];
    uint32_t next;
    const unsigned count = PlanTextPrintStep(cpu, entry, timing, &next);
    if (Lufia2DecompFrameOwnedSpanBudget(entry, fence, ActorBridgeTextPrintStep) < count)
        return;
    Lufia2DecompRomOpcodeSpan fetch;
    const unsigned fetched = fence - entry < 32u ? fence - entry : 32u;
    const bool prepared = Lufia2DecompPrepareRomOpcodeSpan(cpu, entry, fetched, &fetch);
    TextPrintClock clock = {.span = {.cpu = cpu,
                                     .bank = 0x800000u,
                                     .timing = timing,
                                     .count = count,
                                     .opcode_span = prepared ? &fetch : NULL}};
    const Lufia2Memory memory = {TextPrintRead, TextPrintWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    ActorBridgeLoad(cpu, &state);
    const uint64_t start = cpu->master_cycles;
    const Lufia2ExecutionResult result = Lufia2TextPrintStep(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock.span);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == next);
    assert(clock.span.index == count && !clock.span.remaining);
    assert(cpu->master_cycles - start <= reserve);
    ActorBridgeStore(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.span.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}

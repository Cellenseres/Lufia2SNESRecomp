#include "text_hooks.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#include <string.h>
#include "common_cpu_infra.h"
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "native_opcode_window.h"
#include "snes/dma.h"
#include "snes/snes.h"

extern Snes *g_snes;

static bool TextBanksMapLowRam(uint8_t bank) {
    return bank < 0x40u || (bank >= 0x80u && bank < 0xc0u);
}

bool Lufia2TextStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
#if defined(LUFIA2_HAVE_NATIVE_TEXT_PRINT_STEPS)
    return hook == Lufia2TextStepHook &&
        (pc == 0x809cb8u || pc == 0x809cd9u || pc == 0x809d00u || pc == 0x809d35u ||
         pc == 0x80bce4u || pc == 0x80bcf5u || pc == 0x80bd02u ||
         pc == 0x80bd3cu || pc == 0x80bd08u);
#else
    (void)pc;
    (void)hook;
    return false;
#endif
}

#if defined(LUFIA2_HAVE_NATIVE_TEXT_PRINT_STEPS)
#include "lufia2/text_print_steps.h"

_Static_assert(LUFIA2_TEXT_PRINT_MAX_OPCODES <= LUFIA2_TEXT_LOOP_MAX_OPCODES &&
                   LUFIA2_TEXT_LOOP_MAX_OPCODES <= 32u,
               "Text step progress mask");

static bool TextGuestByte(const CpuState *cpu, uint8_t bank, uint16_t address, uint8_t *value) {
    if ((bank & 0x7fu) >= 0x40u)
        return false;
    if (address < 0x2000u) {
        *value = cpu->ram[address];
        return true;
    }
    const Cart *cart = g_snes ? g_snes->cart : NULL;
    if (address < 0x8000u || !cart || !cart->rom || cart->type != CART_LOROM)
        return false;
    const uint32_t offset = ((uint32_t)(bank & 0x7fu) << 15) | (address & 0x7fffu);
    if (offset >= cart->romSize)
        return false;
    *value = cart->rom[offset];
    return true;
}

/* Returns zero when a branch depends on memory outside WRAM and ROM. */
static unsigned PlanTextLoopStep(const CpuState *cpu, uint32_t entry,
                                 FixedSpanOpcode *plan, uint32_t *next) {
    const uint8_t *ram = cpu->ram;
    unsigned count = 0u;
#define LOOP_OPCODE(pc, fetched, cycles, data)                                         \
    (plan[count++] = (FixedSpanOpcode){pc, fetched, cycles, data})
    if (entry == 0x809d35u) {
        LOOP_OPCODE(0x9d35u, 2u, 3u, 0u);
        LOOP_OPCODE(0x9d37u, 1u, 2u, 0u);
        LOOP_OPCODE(0x9d38u, 1u, 2u, 0u);
        LOOP_OPCODE(0x9d39u, 2u, 3u, 0u);
        *next = 0x809d3bu;
        return count;
    }
    if (entry == 0x809cb8u) {
        const uint8_t countdown = ram[0x1d0ffu];
        LOOP_OPCODE(0x9cb8u, 4u, 5u, 1u);
        LOOP_OPCODE(0x9cbcu, 2u, countdown ? 2u : 3u, 0u);
        if (countdown) {
            LOOP_OPCODE(0x9cbeu, 2u, 2u, 0u);
            LOOP_OPCODE(0x9cc0u, 2u, countdown >= 3u ? 3u : 2u, 0u);
            if (countdown < 3u) {
                LOOP_OPCODE(0x9cc2u, 1u, 2u, 0u);
                LOOP_OPCODE(0x9cc3u, 4u, 5u, 1u);
                *next = 0x809cc7u;
                return count;
            }
            LOOP_OPCODE(0x9cc8u, 1u, 2u, 0u);
            LOOP_OPCODE(0x9cc9u, 4u, 5u, 1u);
        }
        LOOP_OPCODE(0x9ccdu, 1u, 3u, 1u);
        LOOP_OPCODE(0x9cceu, 1u, 3u, 1u);
        LOOP_OPCODE(0x9ccfu, 2u, 3u, 0u);
        LOOP_OPCODE(0x9cd1u, 2u, 3u, 0u);
        LOOP_OPCODE(0x9cd3u, 3u, 4u, 1u);
        LOOP_OPCODE(0x9cd6u, 3u, 4u, 1u);
        *next = 0x809cd9u;
        return count;
    }
    if (entry == 0x809cd9u) {
        uint8_t script_bank = ram[0x09b9u];
        uint8_t return_bank = ram[0x1259u];
        for (unsigned pass = 0u; pass < 2u; ++pass) {
            if ((script_bank & 0x7fu) >= 0x40u)
                return 0u;
            LOOP_OPCODE(0x9cd9u, 3u, 4u, 1u);
            LOOP_OPCODE(0x9cdcu, 1u, 3u, 1u);
            LOOP_OPCODE(0x9cddu, 1u, 4u, 1u);
            LOOP_OPCODE(0x9cdeu, 3u, 5u, 2u);
            LOOP_OPCODE(0x9ce1u, 3u, 4u, 1u);
            LOOP_OPCODE(0x9ce4u, 2u, return_bank ? 2u : 3u, 0u);
            if (!return_bank)
                break;
            const bool counting = (uint8_t)(ram[0x125au] - 1u) != 0u;
            LOOP_OPCODE(0x9ce6u, 3u, 6u, 2u);
            LOOP_OPCODE(0x9ce9u, 2u, counting ? 3u : 2u, 0u);
            if (counting)
                break;
            LOOP_OPCODE(0x9cebu, 2u, 3u, 0u);
            LOOP_OPCODE(0x9cedu, 3u, 5u, 2u);
            LOOP_OPCODE(0x9cf0u, 3u, 5u, 2u);
            LOOP_OPCODE(0x9cf3u, 2u, 3u, 0u);
            LOOP_OPCODE(0x9cf5u, 3u, 4u, 1u);
            LOOP_OPCODE(0x9cf8u, 3u, 4u, 1u);
            LOOP_OPCODE(0x9cfbu, 3u, 4u, 1u);
            LOOP_OPCODE(0x9cfeu, 2u, 3u, 0u);
            script_bank = return_bank;
            return_bank = 0u;
        }
        *next = 0x809d00u;
        return count;
    }
    const uint16_t y = cpu->Y;
    LOOP_OPCODE(0x9d00u, 3u, 5u, 2u);
    LOOP_OPCODE(0x9d03u, 3u, 4u, 1u);
    LOOP_OPCODE(0x9d06u, 1u, 2u, 0u);
    LOOP_OPCODE(0x9d07u, 3u, 4u, 1u);
    LOOP_OPCODE(0x9d0au, 2u, 2u, 0u);
    const bool window_open = (ram[0x099bu] & 0x01u) != 0u;
    LOOP_OPCODE(0x9d0cu, 2u, window_open ? 2u : 3u, 0u);
    if (!window_open) {
        *next = 0x809d2eu;
        return count;
    }
    uint8_t byte;
    if (!TextGuestByte(cpu, cpu->DB, y, &byte))
        return 0u;
    LOOP_OPCODE(0x9d0eu, 3u, y >= 0x100u ? 5u : 4u, 1u);
    LOOP_OPCODE(0x9d11u, 2u, 2u, 0u);
    LOOP_OPCODE(0x9d13u, 2u, byte < 0x10u ? 3u : 2u, 0u);
    if (byte < 0x10u) {
        LOOP_OPCODE(0x9d31u, 1u, 2u, 0u);
        *next = 0x809d32u;
        return count;
    }
    LOOP_OPCODE(0x9d15u, 3u, 4u, 1u);
    LOOP_OPCODE(0x9d18u, 3u, 4u, 1u);
    LOOP_OPCODE(0x9d1bu, 2u, 2u, 0u);
    LOOP_OPCODE(0x9d1du, 2u, byte >= 0x80u ? 3u : 2u, 0u);
    if (byte >= 0x80u) {
        *next = 0x809d22u;
        return count;
    }
    LOOP_OPCODE(0x9d1fu, 3u, 4u, 0u);
    *next = 0x80bce4u;
#undef LOOP_OPCODE
    return count;
}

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
    return pc == 0xbd02u || pc == 0xbd43u || pc == 0xbd46u || pc == 0xbd52u || pc == 0xbd5fu ||
        pc == 0x9cdeu || pc == 0x9cedu || pc == 0x9cf0u || pc == 0x9d00u;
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

static bool TextLoopEntry(uint32_t entry) {
    return entry == 0x809cb8u || entry == 0x809cd9u || entry == 0x809d00u || entry == 0x809d35u;
}

static uint32_t TextStepFence(uint32_t entry) {
    switch (entry) {
    case 0x809cb8u: return 0x809cd9u;
    case 0x809cd9u: return 0x809d00u;
    case 0x809d00u: return 0x809d32u;
    case 0x809d35u: return 0x809d3bu;
    case 0x80bd3cu: return 0x80bd6bu;
    case 0x80bd08u: return 0x80bd38u;
    default: return 0x80bd05u;
    }
}

void Lufia2TextStepHook(CpuState *cpu, uint32_t entry) {
    const unsigned reserve = 768u;
    const bool loop = TextLoopEntry(entry);
    const bool pushes = entry == 0x809cb8u || entry == 0x809cd9u;
    if (!Lufia2TextStepHookOwned(entry, Lufia2TextStepHook) || cpu != &g_cpu ||
        !cpu->ram || cpu->PB != 0x80u || cpu->D || cpu->_flag_D || cpu->m_flag != 1u ||
        (cpu->x_flag && entry != 0x809cb8u) || (cpu->DB & 0x7fu) >= 0x40u ||
        (pushes && (cpu->S < 0x1f02u || cpu->S > 0x1fffu)) ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeOpcodeWindowTimingSupported(cpu, entry, reserve, 0x1ffdu, false) ||
        g_snes->dma->hdmaPendingInit ||
        (!g_snes->hdmaBeamOff && Lufia2BridgeHdmaMayTransfer()))
        return;
    const uint32_t fence = TextStepFence(entry);
    if (!Lufia2DecompFrameRangeAllows(entry, fence, Lufia2TextStepHookOwned))
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return;
    FixedSpanOpcode timing[LUFIA2_TEXT_LOOP_MAX_OPCODES];
    uint32_t next;
    const unsigned count = loop ? PlanTextLoopStep(cpu, entry, timing, &next)
                                : PlanTextPrintStep(cpu, entry, timing, &next);
    if (!count ||
        Lufia2DecompFrameOwnedSpanBudget(entry, fence, Lufia2TextStepHook) < count)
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
    Lufia2BridgeLoadCpuState(cpu, &state);
    const uint64_t start = cpu->master_cycles;
    const Lufia2ExecutionResult result = loop ? Lufia2TextEngineLoopStep(&memory, &state, entry)
                                              : Lufia2TextPrintStep(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock.span);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == next);
    assert(clock.span.index == count && !clock.span.remaining);
    assert(cpu->master_cycles - start <= reserve);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.span.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}

bool Lufia2DecompTextStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return Lufia2TextStepHookOwned(pc, hook);
}

#if defined(LUFIA2_HAVE_NATIVE_TEXT_PRINT_STEPS)
static bool FieldTextBodyReady(const CpuState *cpu) {
    if (cpu->ram[0x1259u] || cpu->ram[0x1d0ffu])
        return false;
    const uint16_t pointer = cpu->ram[0x09b7u] | (uint16_t)cpu->ram[0x09b8u] << 8;
    uint8_t next_byte;
    if (pointer < 0x8000u || !TextGuestByte(cpu, cpu->ram[0x09b9u], pointer, &next_byte))
        return false;
    if (cpu->ram[0x099bu] & 1u)
        return next_byte >= 0x10u && next_byte < 0x80u;
    if (next_byte == 0x33u) {
        const unsigned actor = cpu->ram[0x1269u];
        return actor < 0x80u && (cpu->ram[0x0622u + actor] & 0x88u);
    }
    if (next_byte == 0x37u && pointer < UINT16_MAX) {
        uint8_t wait_frames;
        const unsigned elapsed = (cpu->ram[0x099bu] & 0x20u) ? cpu->ram[0x42u] : 0u;
        return TextGuestByte(cpu, cpu->ram[0x09b9u], (uint16_t)(pointer + 1u), &wait_frames) &&
            elapsed < wait_frames;
    }
    return false;
}
#endif

bool Lufia2DecompDirectFieldTextReady(const CpuState *cpu, bool *body_ready) {
#if defined(LUFIA2_HAVE_NATIVE_TEXT_PRINT_STEPS)
    if (cpu != &g_cpu || !cpu->ram || cpu->PB != 0x80u || cpu->emulation ||
        cpu->D || cpu->_flag_D || cpu->m_flag != 1u || !TextBanksMapLowRam(cpu->DB) ||
        !(cpu->ram[0x099bu] & 0x80u))
        return false;
    *body_ready = !(cpu->ram[0x099bu] & 0x0au) && FieldTextBodyReady(cpu);
    return true;
#else
    (void)cpu;
    (void)body_ready;
    return false;
#endif
}
#endif
#endif

#include "poker_hooks.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_POKER_RUN)
#include "lufia2/poker.h"
#include "menu_span_timing.h"
#include "minigame_timed_span.h"
#include "poker_timing.h"
#include "wram_words.h"

extern Snes *g_snes;

typedef struct PokerRunProjection {
    uint16_t hand;
    uint16_t opponent;
} PokerRunProjection;

static bool PokerRunRegistersSupported(const CpuState *cpu) {
    return cpu->ram && cpu->PB == 0x84u && !cpu->emulation && cpu->m_flag <= 1u &&
        !cpu->x_flag && !cpu->D && !cpu->_flag_D &&
        (cpu->DB == 0x7eu || cpu->DB == 0u || cpu->DB == 0x80u) &&
        cpu->S >= 0x1f20u && cpu->S <= 0x1ffcu;
}

static bool AppendPokerRunPhase(MinigameTimedSpan *clock, uint16_t pc,
                                PokerRunProjection projection) {
    const CpuState *cpu = clock->call.cpu;
    for (;;) {
        const MinigameTimingPhase *phase = Lufia2FindPokerRunPhase(pc);
        if (!phase || clock->span.count + phase->count + 1u >= clock->capacity)
            return false;
        for (unsigned i = 0u; i < phase->count; ++i) {
            const FixedSpanOpcode *op = phase->opcodes + i;
            switch (op->pc) {
            case 0xb89au:
            case 0xb8acu:
            case 0xb8ffu: projection.hand = 0u; break;
            case 0xb8a1u:
            case 0xb8b1u:
            case 0xb90eu: ++projection.hand; break;
            case 0xb8d4u: projection.opponent = 1u; break;
            case 0xb8d9u: ++projection.opponent; break;
            default: break;
            }
            unsigned cycles = op->cycles;
            if (op->pc == 0xb906u) {
                if (projection.hand > 3u)
                    return false;
                const unsigned index = projection.hand * 2u;
                if ((0x7107u >> 8) != ((0x7107u + index) >> 8))
                    ++cycles;
            }
            Lufia2AppendMinigameOpcode(clock, (FixedSpanOpcode){op->pc, op->fetched, (uint8_t)cycles, op->data_bytes});
        }
        if (phase->return_pc)
            clock->return_pc = 0x840000u | phase->return_pc;
        if (!phase->branch)
            return true;
        bool taken;
        uint16_t target;
        switch (phase->branch) {
        case 0xb871u:
            taken = Lufia2ReadWramWord(cpu, 0xb55u) >= 10u;
            target = taken ? 0xb886u : 0xb873u;
            break;
        case 0xb877u:
            taken = !((uint16_t)(Lufia2ReadWramWord(cpu, 0xb57u) - 1u) & 0x8000u);
            target = taken ? 0xb87cu : 0xb879u;
            break;
        case 0xb8a8u:
            taken = projection.hand != 4u;
            target = taken ? 0xb89eu : 0xb8aau;
            break;
        case 0xb8b8u:
            taken = projection.hand != 4u;
            target = taken ? 0xb8aeu : 0xb8bau;
            break;
        case 0xb8e0u:
            taken = projection.opponent != 4u;
            target = taken ? 0xb8d6u : 0xb8e2u;
            break;
        case 0xb8e5u:
            taken = !Lufia2ReadWramWord(cpu, 0x7107u);
            target = taken ? 0xb8eau : 0xb8e7u;
            break;
        case 0xb8fdu:
            taken = Lufia2ReadWramWord(cpu, 0x713fu) == 3u;
            target = taken ? 0xb922u : 0xb8ffu;
            break;
        case 0xb909u:
            taken = !Lufia2ReadWramWord(cpu, 0x7107u + projection.hand * 2u);
            target = taken ? 0xb90eu : 0xb90bu;
            break;
        case 0xb915u:
            taken = projection.hand != 4u;
            target = taken ? 0xb901u : 0xb917u;
            break;
        case 0xb91au:
            taken = (uint16_t)(Lufia2ReadWramWord(cpu, 0x713du) - 1u) != 0u;
            target = taken ? 0xb8bau : 0xb91cu;
            break;
        case 0xb93cu:
            taken = Lufia2ReadWramWord(cpu, 0u) != 0u;
            target = taken ? 0xb973u : 0xb93eu;
            break;
        case 0xb969u:
            taken = (uint16_t)(Lufia2ReadWramWord(cpu, 0x69dcu) + Lufia2ReadWramWord(cpu, 0x714bu)) < 60000u;
            target = taken ? 0xb96eu : 0xb96bu;
            break;
        case 0xb976u:
            taken = Lufia2ReadWramWord(cpu, 0x7107u) != 0u;
            target = taken ? 0xb980u : 0xb978u;
            break;
        case 0xb993u:
            taken = ((uint16_t)(Lufia2ReadWramWord(cpu, 0x69dcu) + Lufia2ReadWramWord(cpu, 0x714bu) - 9999u) & 0x8000u) != 0u;
            target = taken ? 0xb998u : 0xb995u;
            break;
        case 0xb9deu:
            taken = Lufia2ReadWramWord(cpu, 0u) != 0u;
            target = taken ? 0xba19u : 0xb9e0u;
            break;
        default: return false;
        }
        Lufia2AppendMinigameOpcode(clock, (FixedSpanOpcode){phase->branch, 2u, (uint8_t)(taken ? 3u : 2u), 0u});
        pc = target;
    }
}

static bool PreparePokerRunClock(MinigameTimedSpan *clock, uint32_t pc) {
    const CpuState *cpu = clock->call.cpu;
    Lufia2ResetMinigameTimedSpan(clock);
    if (!g_snes || !g_snes->cart || !g_snes->cart->rom ||
        g_snes->cart->type != CART_LOROM || g_snes->cart->romSize < 0x140000u ||
        (pc >> 16) != 0x84u || !PokerRunRegistersSupported(cpu))
        return false;
    const MinigameTimingPhase *phase = Lufia2FindPokerRunPhase((uint16_t)pc);
    if (!phase || cpu->m_flag != phase->byte_mode ||
        (cpu->DB != 0x7eu && pc != 0x84b827u && pc != 0x84b832u))
        return false;
    const PokerRunProjection projection = {Lufia2ReadWramWord(cpu, 0x17u), Lufia2ReadWramWord(cpu, 0x11u)};
    return AppendPokerRunPhase(clock, (uint16_t)pc, projection) &&
        Lufia2MenuSpanWindowSupported(&clock->span, clock->return_pc);
}

RecompReturn Lufia2TimedPokerRun(CpuState *cpu, uint32_t entry) {
    const MinigameTimedFunction run = entry == 0x84b827u ? Lufia2PokerRun : NULL;
    FixedSpanOpcode opcodes[512u];
    MinigameTimedSpan clock = {.opcodes = opcodes, .capacity = sizeof opcodes / sizeof *opcodes,
                            .prepare = PreparePokerRunClock};
    return Lufia2RunMinigameTimedSpan(cpu, entry, run, &clock);
}
#endif

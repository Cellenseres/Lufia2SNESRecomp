#include "poker_hooks.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_POKER_PLAYER)
#include "lufia2/poker.h"
#include "menu_span_timing.h"
#include "minigame_timed_span.h"
#include "poker_timing.h"
#include "wram_words.h"
#include "fixed_span_arithmetic.h"
#include "lufia2/special_menu.h"

extern Snes *g_snes;

typedef struct PokerPlayerProjection {
    uint16_t balance;
    uint16_t cost;
    uint16_t raise;
} PokerPlayerProjection;

static bool AppendPokerPlayerPhase(MinigameTimedSpan *clock, uint16_t pc,
                                   PokerPlayerProjection projection) {
    const CpuState *cpu = clock->call.cpu;
    for (;;) {
        const MinigameTimingPhase *phase = Lufia2FindPokerPlayerPhase(pc);
        if (!phase || clock->span.count + phase->count + 1u >= clock->capacity)
            return false;
        for (unsigned i = 0u; i < phase->count; ++i)
            clock->opcodes[clock->span.count++] = phase->opcodes[i];
        if (phase->return_pc)
            clock->return_pc = 0x840000u | phase->return_pc;
        if (!phase->branch) return true;
        bool taken;
        uint16_t target;
        switch (phase->branch) {
        case 0xc042u:
            taken = projection.balance >= projection.cost; target = 0xc04fu; break;
        case 0xc047u:
            taken = ((uint16_t)(Lufia2ReadWramWord(cpu, 0xb57u) - 1u) & 0x8000u) != 0u;
            target = 0xc054u; break;
        case 0xc0cdu:
            taken = projection.raise < Lufia2ReadWramWord(cpu, 0x69e0u); target = 0xc111u; break;
        case 0xc0deu:
            taken = Lufia2ReadWramWord(cpu, 0xb57u) != 0u; target = 0xc111u; break;
        case 0xc0e7u:
            taken = projection.balance >= Lufia2ReadWramWord(cpu, 0x600cu); target = 0xc111u; break;
        case 0xc0ecu:
            taken = !projection.balance; target = 0xc10cu;
            projection.raise = taken ? Lufia2ReadWramWord(cpu, 0x69e0u) : projection.balance / 10u;
            break;
        case 0xc11au:
            taken = ((uint16_t)(Lufia2ReadWramWord(cpu, 0x7127u) + projection.raise - 99u) & 0x8000u) != 0u;
            target = 0xc128u; break;
        case 0xc165u:
            taken = Lufia2ReadWramWord(cpu, 0x69e0u) == projection.raise; target = 0xc17au; break;
        case 0xc170u: {
            const uint8_t saved = cpu->ram[(uint16_t)(cpu->S + 1u)];
            if (saved & 0x38u) return false;
            taken = !(saved & 0x80u); target = 0xc177u; break;
        }
        case 0xc197u:
            taken = cpu->A != 3u; target = 0xc19cu; break;
        case 0xc1acu:
            taken = Lufia2ReadWramWord(cpu, 0u) != 2u; target = 0xc1b6u; break;
        default: return false;
        }
        clock->opcodes[clock->span.count++] = (FixedSpanOpcode){phase->branch, 2u,
            (uint8_t)(taken ? 3u : 2u), 0u};
        pc = taken ? target : (uint16_t)(phase->branch + 2u);
    }
}

static bool PokerPlayerWindowSupported(const MinigameTimedSpan *clock) {
    CpuState *cpu = clock->call.cpu;
    unsigned budget = 64u;
    for (unsigned i = 0u; i < clock->span.count; ++i) {
        const FixedSpanOpcode *op = clock->opcodes + i;
        budget += op->fetched * cpu_region_speed(clock->span.bank | op->pc) +
            op->data_bytes * 12u + (op->cycles - op->fetched - op->data_bytes) * 6u;
    }
    budget = (unsigned)Lufia2RuntimeBudgetWithRefresh(budget);
    if (cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - budget ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, 0x84c028u, 0x1ffcu, true, 1363u, budget) ||
        !g_snes->hdmaBeamOff || g_snes->vPos >= 262u) return false;
    const unsigned lines = (g_snes->vPos < 225u ? 225u : 262u) - g_snes->vPos;
    if (lines * 1364u - g_snes->hPos <= budget) return false;
    return Lufia2RuntimeRefreshAligned(cpu);
}

static bool PreparePokerPlayerClock(MinigameTimedSpan *clock, uint32_t pc) {
    const CpuState *cpu = clock->call.cpu;
    Lufia2ResetMinigameTimedSpan(clock);
    if (!cpu->ram || !g_snes || !g_snes->cart || !g_snes->cart->rom ||
        g_snes->cart->type != CART_LOROM || g_snes->cart->romSize < 0x28000u ||
        pc >> 16 != 0x84u || cpu->PB != 0x84u || cpu->emulation ||
        cpu->m_flag > 1u || cpu->x_flag > 1u || cpu->host_return_valid < 2u ||
        cpu->host_return_valid > 3u || cpu->S < 0x1f20u || cpu->S > 0x1ffcu)
        return false;
    const MinigameTimingPhase *phase = Lufia2FindPokerPlayerPhase((uint16_t)pc);
    if (!phase) return false;
    if (pc != 0x84a607u && pc != 0x84a60bu) {
        if (cpu->x_flag || cpu->D || cpu->_flag_D || cpu->DB != 0x7eu) return false;
        const bool normalizes = pc == 0x84c07cu || pc == 0x84c0c5u ||
            pc == 0x84c16fu || pc == 0x84c18au || pc == 0x84c1a5u || pc == 0x84c1e5u;
        if (!normalizes && cpu->m_flag != phase->byte_mode) return false;
    }
    const uint16_t stake = Lufia2ReadWramWord(cpu, 0x7127u) | 0x0a00u;
    const PokerPlayerProjection projection = {Lufia2ReadWramWord(cpu, 0xb55u),
        (uint16_t)((stake & 255u) * (stake >> 8)), Lufia2ReadWramWord(cpu, 0xbu)};
    return AppendPokerPlayerPhase(clock, (uint16_t)pc, projection) && PokerPlayerWindowSupported(clock);
}

RecompReturn Lufia2TimedPokerPlayer(CpuState *cpu, uint32_t entry) {
    MinigameTimedFunction run;
    switch (entry) {
    case 0x84c028u: run = Lufia2PokerTakePlayerTurn; break;
    case 0x84a607u: run = Lufia2SpecialMenuSendSound; break;
    default: run = NULL; break;
    }
    FixedSpanOpcode opcodes[128u];
    MinigameTimedSpan clock = {.opcodes = opcodes, .capacity = sizeof opcodes / sizeof *opcodes,
                            .checkpoint = Lufia2FixedSpanArithmeticWait,
                            .prepare = PreparePokerPlayerClock};
    return Lufia2RunMinigameTimedSpan(cpu, entry, run, &clock);
}
#endif

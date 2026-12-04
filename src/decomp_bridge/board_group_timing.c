#include "board_group_timing.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_BOARD_GROUP)
#include "lufia2/board_game.h"
#include "menu_span_timing.h"
#include "minigame_timed_span.h"

typedef struct BoardGroupPhase {
    uint16_t pc;
    uint16_t branch;
    uint16_t return_pc;
    uint8_t byte_mode;
    unsigned count;
    const FixedSpanOpcode *opcodes;
} BoardGroupPhase;

static const FixedSpanOpcode board_group_d016[] = {
    {0xd016u, 1u, 3u, 1u},
    {0xd017u, 2u, 3u, 0u},
    {0xd019u, 2u, 3u, 1u},
    {0xd01bu, 2u, 3u, 1u},
    {0xd01du, 2u, 2u, 0u},
    {0xd01fu, 3u, 6u, 2u},
};

static const FixedSpanOpcode board_group_d022[] = {
    {0xd022u, 3u, 6u, 2u},
};

static const FixedSpanOpcode board_group_d025[] = {
    {0xd025u, 2u, 2u, 0u},
    {0xd027u, 2u, 3u, 1u},
    {0xd029u, 3u, 3u, 0u},
    {0xd02cu, 2u, 4u, 2u},
    {0xd02eu, 2u, 3u, 0u},
    {0xd030u, 3u, 5u, 2u},
    {0xd033u, 1u, 2u, 0u},
    {0xd034u, 1u, 2u, 0u},
    {0xd035u, 1u, 2u, 0u},
    {0xd036u, 2u, 7u, 5u},
    {0xd038u, 2u, 4u, 2u},
    {0xd03au, 3u, 5u, 2u},
    {0xd03du, 3u, 3u, 0u},
};

static const FixedSpanOpcode board_group_d042[] = {
    {0xd042u, 3u, 3u, 0u},
    {0xd045u, 2u, 4u, 2u},
    {0xd047u, 2u, 4u, 2u},
    {0xd049u, 3u, 3u, 0u},
};

static const FixedSpanOpcode board_group_d04e[] = {
    {0xd04eu, 3u, 3u, 0u},
    {0xd051u, 2u, 4u, 2u},
    {0xd053u, 2u, 3u, 0u},
    {0xd066u, 3u, 3u, 0u},
    {0xd069u, 3u, 3u, 0u},
    {0xd06cu, 2u, 4u, 2u},
    {0xd06eu, 3u, 3u, 0u},
    {0xd071u, 2u, 4u, 2u},
    {0xd073u, 2u, 7u, 5u},
    {0xd075u, 1u, 2u, 0u},
    {0xd076u, 1u, 2u, 0u},
    {0xd077u, 1u, 2u, 0u},
    {0xd078u, 2u, 4u, 2u},
    {0xd07au, 2u, 4u, 2u},
    {0xd07cu, 3u, 6u, 2u},
};

static const FixedSpanOpcode board_group_d055[] = {
    {0xd055u, 3u, 3u, 0u},
    {0xd058u, 2u, 4u, 2u},
    {0xd05au, 2u, 4u, 2u},
    {0xd05cu, 3u, 3u, 0u},
};

static const FixedSpanOpcode board_group_d061[] = {
    {0xd061u, 3u, 3u, 0u},
    {0xd064u, 2u, 4u, 2u},
    {0xd066u, 3u, 3u, 0u},
    {0xd069u, 3u, 3u, 0u},
    {0xd06cu, 2u, 4u, 2u},
    {0xd06eu, 3u, 3u, 0u},
    {0xd071u, 2u, 4u, 2u},
    {0xd073u, 2u, 7u, 5u},
    {0xd075u, 1u, 2u, 0u},
    {0xd076u, 1u, 2u, 0u},
    {0xd077u, 1u, 2u, 0u},
    {0xd078u, 2u, 4u, 2u},
    {0xd07au, 2u, 4u, 2u},
    {0xd07cu, 3u, 6u, 2u},
};

static const FixedSpanOpcode board_group_d066[] = {
    {0xd066u, 3u, 3u, 0u},
    {0xd069u, 3u, 3u, 0u},
    {0xd06cu, 2u, 4u, 2u},
    {0xd06eu, 3u, 3u, 0u},
    {0xd071u, 2u, 4u, 2u},
    {0xd073u, 2u, 7u, 5u},
    {0xd075u, 1u, 2u, 0u},
    {0xd076u, 1u, 2u, 0u},
    {0xd077u, 1u, 2u, 0u},
    {0xd078u, 2u, 4u, 2u},
    {0xd07au, 2u, 4u, 2u},
    {0xd07cu, 3u, 6u, 2u},
};

static const FixedSpanOpcode board_group_d06e[] = {
    {0xd06eu, 3u, 3u, 0u},
    {0xd071u, 2u, 4u, 2u},
    {0xd073u, 2u, 7u, 5u},
    {0xd075u, 1u, 2u, 0u},
    {0xd076u, 1u, 2u, 0u},
    {0xd077u, 1u, 2u, 0u},
    {0xd078u, 2u, 4u, 2u},
    {0xd07au, 2u, 4u, 2u},
    {0xd07cu, 3u, 6u, 2u},
};

static const FixedSpanOpcode board_group_d073[] = {
    {0xd073u, 2u, 7u, 5u},
    {0xd075u, 1u, 2u, 0u},
    {0xd076u, 1u, 2u, 0u},
    {0xd077u, 1u, 2u, 0u},
    {0xd078u, 2u, 4u, 2u},
    {0xd07au, 2u, 4u, 2u},
    {0xd07cu, 3u, 6u, 2u},
};

static const FixedSpanOpcode board_group_d07f[] = {
    {0xd07fu, 2u, 7u, 5u},
    {0xd081u, 1u, 2u, 0u},
    {0xd082u, 1u, 2u, 0u},
    {0xd083u, 1u, 2u, 0u},
    {0xd084u, 2u, 4u, 2u},
    {0xd086u, 3u, 6u, 2u},
};

static const FixedSpanOpcode board_group_d089[] = {
    {0xd089u, 2u, 7u, 4u},
};

static const FixedSpanOpcode board_group_d08d[] = {
    {0xd08du, 3u, 6u, 2u},
};

static const FixedSpanOpcode board_group_d090[] = {
    {0xd090u, 1u, 4u, 2u},
    {0xd091u, 3u, 6u, 2u},
};

static const FixedSpanOpcode board_group_d094[] = {
    {0xd094u, 1u, 5u, 2u},
    {0xd095u, 2u, 7u, 4u},
};

static const FixedSpanOpcode board_group_d099[] = {
    {0xd099u, 1u, 4u, 1u},
};

static const BoardGroupPhase board_group_phases[] = {
    {0xd016u, 0x0000u, 0x0000u, 0u, sizeof board_group_d016 / sizeof board_group_d016[0], board_group_d016},
    {0xd022u, 0x0000u, 0x0000u, 1u, sizeof board_group_d022 / sizeof board_group_d022[0], board_group_d022},
    {0xd025u, 0xd040u, 0x0000u, 1u, sizeof board_group_d025 / sizeof board_group_d025[0], board_group_d025},
    {0xd042u, 0xd04cu, 0x0000u, 0u, sizeof board_group_d042 / sizeof board_group_d042[0], board_group_d042},
    {0xd04eu, 0x0000u, 0x0000u, 0u, sizeof board_group_d04e / sizeof board_group_d04e[0], board_group_d04e},
    {0xd055u, 0xd05fu, 0x0000u, 0u, sizeof board_group_d055 / sizeof board_group_d055[0], board_group_d055},
    {0xd061u, 0x0000u, 0x0000u, 0u, sizeof board_group_d061 / sizeof board_group_d061[0], board_group_d061},
    {0xd066u, 0x0000u, 0x0000u, 0u, sizeof board_group_d066 / sizeof board_group_d066[0], board_group_d066},
    {0xd06eu, 0x0000u, 0x0000u, 0u, sizeof board_group_d06e / sizeof board_group_d06e[0], board_group_d06e},
    {0xd073u, 0x0000u, 0x0000u, 0u, sizeof board_group_d073 / sizeof board_group_d073[0], board_group_d073},
    {0xd07fu, 0x0000u, 0x0000u, 0u, sizeof board_group_d07f / sizeof board_group_d07f[0], board_group_d07f},
    {0xd089u, 0xd08bu, 0x0000u, 0u, sizeof board_group_d089 / sizeof board_group_d089[0], board_group_d089},
    {0xd08du, 0x0000u, 0x0000u, 0u, sizeof board_group_d08d / sizeof board_group_d08d[0], board_group_d08d},
    {0xd090u, 0x0000u, 0x0000u, 0u, sizeof board_group_d090 / sizeof board_group_d090[0], board_group_d090},
    {0xd094u, 0xd097u, 0x0000u, 0u, sizeof board_group_d094 / sizeof board_group_d094[0], board_group_d094},
    {0xd099u, 0x0000u, 0xd09au, 0u, sizeof board_group_d099 / sizeof board_group_d099[0], board_group_d099},
};

enum { BOARD_GROUP_CLOCK_CAPACITY = 256u };

static const BoardGroupPhase *FindBoardGroupPhase(uint16_t pc) {
    for (unsigned i = 0u; i < sizeof board_group_phases / sizeof board_group_phases[0]; ++i)
        if (board_group_phases[i].pc == pc)
            return board_group_phases + i;
    return NULL;
}

static uint16_t BoardGroupWord(const CpuState *cpu, unsigned address) {
    return cpu->ram[address] | (uint16_t)cpu->ram[address + 1u] << 8;
}

static bool AppendBoardGroupPhase(MinigameTimedSpan *clock, uint16_t pc) {
    const BoardGroupPhase *phase = FindBoardGroupPhase(pc);
    const CpuState *cpu = clock->call.cpu;
    if (!phase || clock->span.count + phase->count + 1u >= clock->capacity)
        return false;
    for (unsigned i = 0u; i < phase->count; ++i) {
        const FixedSpanOpcode *op = phase->opcodes + i;
        Lufia2AppendMinigameOpcode(clock, *op);
    }
    if (phase->return_pc)
        clock->return_pc = 0x840000u | phase->return_pc;
    if (!phase->branch)
        return true;
    bool taken;
    uint16_t target;
    switch (phase->branch) {
    case 0xd040u:
        taken = (BoardGroupWord(cpu, 0x71ceu) & 1u) != 0u;
        target = taken ? 0xd055u : 0xd042u;
        break;
    case 0xd04cu:
    case 0xd05fu:
        taken = (BoardGroupWord(cpu, 0x22u) & 5u) != 0u;
        target = taken ? 0xd066u : phase->branch == 0xd04cu ? 0xd04eu : 0xd061u;
        break;
    case 0xd08bu:
        taken = !((uint16_t)(BoardGroupWord(cpu, 2u) - 1u) & 0x8000u);
        target = taken ? 0xd073u : 0xd08du;
        break;
    case 0xd097u:
        taken = !((uint16_t)(BoardGroupWord(cpu, 4u) - 1u) & 0x8000u);
        target = taken ? 0xd06eu : 0xd099u;
        break;
    default: return false;
    }
    Lufia2AppendMinigameOpcode(clock, (FixedSpanOpcode){phase->branch, 2u, taken ? 3u : 2u, 0u});
    return AppendBoardGroupPhase(clock, target);
}

static bool PrepareBoardGroupClock(MinigameTimedSpan *clock, uint32_t pc) {
    if (!Lufia2PrepareMinigameTimedSpan(clock, pc))
        return false;
    const BoardGroupPhase *phase = FindBoardGroupPhase((uint16_t)pc);
    if (!phase || (pc != 0x84d016u && clock->call.cpu->m_flag != phase->byte_mode))
        return false;
    return AppendBoardGroupPhase(clock, (uint16_t)pc) &&
        Lufia2MenuSpanWindowSupported(&clock->span, clock->return_pc);
}

RecompReturn Lufia2TimedBoardGroup(CpuState *cpu) {
    FixedSpanOpcode opcodes[BOARD_GROUP_CLOCK_CAPACITY];
    MinigameTimedSpan clock = {
        .opcodes = opcodes,
        .capacity = BOARD_GROUP_CLOCK_CAPACITY,
        .prepare = PrepareBoardGroupClock,
    };
    return Lufia2RunMinigameTimedSpan(cpu, 0x84d016u, Lufia2BoardGameMoveSelectedGroup, &clock);
}
#endif

#include "battle_hud_hooks.h"
#include "rom_code_guard.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#include <string.h>
#include "battle_turn_hooks.h"
#include "bridge_call_frame.h"
#include "common_cpu_infra.h"
#include "cpu_state_adapter.h"
#include "fixed_span_clock.h"
#include "lufia2/battle.h"
#include "lufia2/decomp.h"
#include "native_opcode_window.h"
#include "snes/dma.h"
#include "snes/snes.h"
#include "snesrecomp_platform/beam_clock.h"

extern Snes *g_snes;

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_MENU_LEAVES) && defined(LUFIA2_HAVE_NATIVE_BATTLE_STATUS)
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_GAUGE_STEPS)
void Lufia2GaugeStepHook(CpuState *cpu, uint32_t entry);
bool Lufia2GaugeStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return hook == Lufia2GaugeStepHook && (pc == 0x81e308u || pc == 0x81e310u ||
        pc == 0x81e339u || pc == 0x81e33du || pc == 0x81e352u ||
        pc == 0x81e369u || pc == 0x81e380u);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_DIVIDE_BIT_SPANS)
void Lufia2DivideBitSpanHook(CpuState *cpu, uint32_t entry);
bool Lufia2DivideBitHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return pc >= 0x80837eu && pc < 0x80844eu &&
        (pc - 0x80837eu) % 13u == 0u && hook == Lufia2DivideBitSpanHook;
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_WINDOW_STEPS)
void Lufia2BattleWindowStepHook(CpuState *cpu, uint32_t entry);
bool Lufia2BattleWindowStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return hook == Lufia2BattleWindowStepHook && (pc == 0x81e503u || pc == 0x81e527u ||
        pc == 0x81e52du || pc == 0x81e537u || pc == 0x81e53eu ||
        pc == 0x81e542u || pc == 0x81e55du);
}
#endif

#include "battle_clock_common.h"

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_ROW_SPANS)
void Lufia2BattleFrameCellsHook(CpuState *cpu, uint32_t entry);
#endif

bool Lufia2BattleFrameEndsHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_FRAME_ENDS_WINDOW)
    return pc == 0x81e570u && hook == Lufia2BattleFrameEndsWindowHook;
#else
    (void)pc;
    (void)hook;
    return false;
#endif
}

bool Lufia2BattleFrameRowHookOwned(uint32_t pc,
    void (*hook)(CpuState *, uint32_t)) {
    if (Lufia2BattleFrameEndsHookOwned(pc, hook))
        return true;
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_WINDOW_STEPS)
    if (Lufia2BattleWindowStepHookOwned(pc, hook))
        return true;
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_ROW_SPANS)
    return pc == 0x81e553u && hook == Lufia2BattleFrameCellsHook;
#else
    (void)pc;
    (void)hook;
    return false;
#endif
}

static const FixedSpanOpcode battle_window_setup[] = {
    {0xe503u, 1u, 3u, 1u}, {0xe504u, 2u, 2u, 0u}, {0xe506u, 1u, 3u, 1u},
    {0xe507u, 1u, 4u, 1u}, {0xe508u, 3u, 4u, 1u}, {0xe50bu, 1u, 2u, 0u},
    {0xe50cu, 3u, 4u, 1u}, {0xe50fu, 3u, 4u, 1u}, {0xe512u, 3u, 4u, 1u},
    {0xe515u, 3u, 4u, 1u}, {0xe518u, 3u, 4u, 1u}, {0xe51bu, 3u, 5u, 2u},
    {0xe51eu, 1u, 2u, 0u}, {0xe51fu, 3u, 5u, 2u}, {0xe522u, 2u, 3u, 0u},
    {0xe524u, 3u, 6u, 2u}};
static const FixedSpanOpcode battle_window_row_head[] = {{0xe542u, 3u, 5u, 2u},
                                                         {0xe545u, 3u, 5u, 2u},
                                                         {0xe548u, 4u, 6u, 2u},
                                                         {0xe54cu, 3u, 7u, 2u},
                                                         {0xe54fu, 4u, 6u, 2u}};
static const FixedSpanOpcode battle_window_cell_more[] = {{0xe553u, 3u, 7u, 2u},
                                                          {0xe556u, 1u, 2u, 0u},
                                                          {0xe557u, 1u, 2u, 0u},
                                                          {0xe558u, 3u, 8u, 4u},
                                                          {0xe55bu, 2u, 3u, 0u}};
static const FixedSpanOpcode battle_window_cell_last[] = {{0xe553u, 3u, 7u, 2u},
                                                          {0xe556u, 1u, 2u, 0u},
                                                          {0xe557u, 1u, 2u, 0u},
                                                          {0xe558u, 3u, 8u, 4u},
                                                          {0xe55bu, 2u, 2u, 0u}};
static const FixedSpanOpcode battle_window_row_tail[] = {
    {0xe55du, 4u, 6u, 2u}, {0xe561u, 3u, 7u, 2u}, {0xe564u, 3u, 5u, 2u},
    {0xe567u, 1u, 2u, 0u}, {0xe568u, 3u, 3u, 0u}, {0xe56bu, 1u, 2u, 0u},
    {0xe56cu, 3u, 5u, 2u}, {0xe56fu, 1u, 6u, 2u}};
static const FixedSpanOpcode battle_window_sides[] = {
    {0xe570u, 4u, 6u, 2u}, {0xe574u, 3u, 7u, 2u}, {0xe577u, 1u, 2u, 0u},
    {0xe578u, 1u, 2u, 0u}, {0xe579u, 3u, 5u, 2u}, {0xe57cu, 3u, 5u, 2u},
    {0xe57fu, 1u, 2u, 0u}, {0xe580u, 4u, 6u, 2u}, {0xe584u, 3u, 7u, 2u},
    {0xe587u, 3u, 5u, 2u}, {0xe58au, 1u, 2u, 0u}, {0xe58bu, 3u, 3u, 0u},
    {0xe58eu, 1u, 2u, 0u}, {0xe58fu, 3u, 5u, 2u}, {0xe592u, 1u, 6u, 2u}};
static const FixedSpanOpcode battle_window_top_more[] = {
    {0xe527u, 1u, 2u, 0u}, {0xe528u, 1u, 2u, 0u}, {0xe529u, 1u, 2u, 0u},
    {0xe52au, 1u, 2u, 0u}, {0xe52bu, 1u, 2u, 0u}, {0xe52cu, 1u, 2u, 0u},
    {0xe52du, 3u, 8u, 4u}, {0xe530u, 2u, 2u, 0u}};
static const FixedSpanOpcode battle_window_top_last[] = {
    {0xe527u, 1u, 2u, 0u}, {0xe528u, 1u, 2u, 0u}, {0xe529u, 1u, 2u, 0u},
    {0xe52au, 1u, 2u, 0u}, {0xe52bu, 1u, 2u, 0u}, {0xe52cu, 1u, 2u, 0u},
    {0xe52du, 3u, 8u, 4u}, {0xe530u, 2u, 3u, 0u}};
static const FixedSpanOpcode battle_window_middle_more[] = {
    {0xe535u, 2u, 3u, 0u}, {0xe52du, 3u, 8u, 4u}, {0xe530u, 2u, 2u, 0u}};
static const FixedSpanOpcode battle_window_middle_last[] = {
    {0xe535u, 2u, 3u, 0u}, {0xe52du, 3u, 8u, 4u}, {0xe530u, 2u, 3u, 0u}};
static const FixedSpanOpcode battle_window_middle_call[] = {{0xe532u, 3u, 6u, 2u}};
static const FixedSpanOpcode battle_window_bottom_call[] = {{0xe537u, 1u, 2u, 0u},
                                                            {0xe538u, 1u, 2u, 0u},
                                                            {0xe539u, 1u, 2u, 0u},
                                                            {0xe53au, 1u, 2u, 0u},
                                                            {0xe53bu, 3u, 6u, 2u}};
static const FixedSpanOpcode battle_window_finish[] = {{0xe53eu, 2u, 3u, 0u},
                                                       {0xe540u, 1u, 4u, 1u}};

typedef enum BattleWindowPhase {
    WINDOW_SETUP,
    WINDOW_ROW_HEAD,
    WINDOW_CELL,
    WINDOW_ROW_TAIL,
    WINDOW_SIDES,
    WINDOW_AFTER_TOP,
    WINDOW_AFTER_MIDDLE,
    WINDOW_MIDDLE_CALL,
    WINDOW_BOTTOM_CALL,
    WINDOW_FINISH
} BattleWindowPhase;

typedef struct BattleWindowClock {
    FixedSpanClock span;
    BattleWindowPhase phase;
    unsigned fill_count, cells_left, rows_left;
    bool whole_window, bottom;
} BattleWindowClock;

static void SetBattleWindowPhase(BattleWindowClock *clock, BattleWindowPhase phase) {
    const FixedSpanOpcode *timing;
    unsigned count;
    switch (phase) {
    case WINDOW_SETUP:
        timing = battle_window_setup;
        count = 16u;
        break;
    case WINDOW_ROW_HEAD:
        timing = battle_window_row_head;
        count = 5u;
        break;
    case WINDOW_CELL:
        timing =
            clock->cells_left == 1u ? battle_window_cell_last : battle_window_cell_more;
        count = 5u;
        break;
    case WINDOW_ROW_TAIL:
        timing = battle_window_row_tail;
        count = clock->whole_window ? 8u : 7u;
        break;
    case WINDOW_SIDES:
        timing = battle_window_sides;
        count = clock->whole_window ? 15u : 14u;
        break;
    case WINDOW_AFTER_TOP:
        timing = clock->rows_left ? battle_window_top_more : battle_window_top_last;
        count = 8u;
        break;
    case WINDOW_AFTER_MIDDLE:
        timing =
            clock->rows_left ? battle_window_middle_more : battle_window_middle_last;
        count = 3u;
        break;
    case WINDOW_MIDDLE_CALL:
        timing = battle_window_middle_call;
        count = 1u;
        break;
    case WINDOW_BOTTOM_CALL:
        timing = battle_window_bottom_call;
        count = 5u;
        break;
    default:
        assert(phase == WINDOW_FINISH);
        timing = battle_window_finish;
        count = 2u;
        break;
    }
    clock->phase = phase;
    clock->span.timing = timing;
    clock->span.count = count;
    clock->span.index = 0u;
}

static void PrepareBattleWindowAccess(BattleWindowClock *clock) {
    BeginFixedSpanOpcode(&clock->span);
    if (clock->span.index != clock->span.count || clock->span.remaining)
        return;
    BattleWindowPhase next;
    switch (clock->phase) {
    case WINDOW_SETUP:
        next = WINDOW_ROW_HEAD;
        break;
    case WINDOW_ROW_HEAD:
        clock->cells_left = clock->fill_count;
        next = WINDOW_CELL;
        break;
    case WINDOW_CELL:
        next = --clock->cells_left ? WINDOW_CELL : WINDOW_ROW_TAIL;
        break;
    case WINDOW_ROW_TAIL:
        next = clock->bottom ? WINDOW_FINISH : WINDOW_AFTER_TOP;
        break;
    case WINDOW_SIDES:
        --clock->rows_left;
        next = WINDOW_AFTER_MIDDLE;
        break;
    case WINDOW_AFTER_TOP:
    case WINDOW_AFTER_MIDDLE:
        next = clock->rows_left ? WINDOW_MIDDLE_CALL : WINDOW_BOTTOM_CALL;
        break;
    case WINDOW_MIDDLE_CALL:
        next = WINDOW_SIDES;
        break;
    default:
        assert(clock->phase == WINDOW_BOTTOM_CALL);
        clock->bottom = true;
        next = WINDOW_ROW_HEAD;
        break;
    }
    SetBattleWindowPhase(clock, next);
}

static uint8_t BattleWindowRead(void *context, uint32_t address) {
    BattleWindowClock *clock = context;
    PrepareBattleWindowAccess(clock);
    return FixedSpanRead(&clock->span, address);
}

static void BattleWindowWrite(void *context, uint32_t address, uint8_t value) {
    BattleWindowClock *clock = context;
    PrepareBattleWindowAccess(clock);
    FixedSpanWrite(&clock->span, address, value);
}

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_FILL_STEPS)
#include "battle_output_range.h"
#else
static bool BattleWindowOutputSupported(unsigned start, unsigned end) {
    return end <= 0x10000u && (end <= 0x09f2u || start >= 0x0a00u) &&
           (end <= 0x0a3cu || start >= 0x0a3eu) && (end <= 0x1efcu || start >= 0x2000u);
}
#endif

static bool BattleWindowEndsBeamSupported(const CpuState *cpu, unsigned room) {
    const uint32_t entry = 0x81e570u;
    if (cpu->m_flag || cpu->x_flag ||
        (cpu->host_return_valid && cpu->host_return_valid != 2u) ||
        (!Lufia2DecompFrameReturnCpuReady() &&
         !Lufia2DecompFramePairedCallReady(cpu, entry)) ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - room ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1ffdu, true,
            1363u, room) || g_snes->vPos >= 225u ||
        g_snes->dma->hdmaPendingInit ||
        !Lufia2DecompFrameRangeAllows(entry, 0x81e593u, Lufia2BattleFrameEndsHookOwned))
        return false;
    const unsigned fence = g_snes->hdmaBeamOff ? 1364u : 1024u;
    if (room >= fence || g_snes->hPos >= fence - room)
        return false;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    return phase < 1364u && (!charged || charged == cpu->master_cycles);
}

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_FRAME_ENDS_WINDOW)
void Lufia2BattleFrameEndsWindowHook(CpuState *cpu, uint32_t entry) {
    const unsigned count = 14u, reserve = 640u;
    const uint32_t end = 0x81e592u;
    if (!Lufia2BattleFrameEndsHookOwned(entry, Lufia2BattleFrameEndsWindowHook) ||
        cpu != &g_cpu || cpu->PB != 0x81u || cpu->D || cpu->_flag_D ||
        cpu->m_flag || cpu->x_flag || !cpu->ram ||
        (cpu->DB != 0x7eu && cpu->DB != 0x7fu) ||
        cpu->X < 0x8000u || cpu->X > 0xfffcu ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles)
        return;
    const uint8_t *ram = cpu->ram + (cpu->DB == 0x7fu ? 0x10000u : 0u);
    const unsigned width = ram[0x09fau] | (unsigned)ram[0x09fbu] << 8;
    if (!BattleWindowOutputSupported(cpu->Y, cpu->Y + 2u * width + 6u) ||
        cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve, 0x1ffdu, true, false) ||
        !Lufia2DecompFrameRangeAllows(entry, end, Lufia2BattleFrameEndsHookOwned) ||
        Lufia2DecompFrameSpanBudget(entry, end, Lufia2BattleFrameEndsWindowHook) < count)
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return;
    Lufia2DecompRomOpcodeSpan fetch;
    const bool prepared = Lufia2DecompPrepareRomOpcodeSpan(cpu, entry, 32u, &fetch);
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x810000u, .timing = battle_window_sides,
        .count = count, .opcode_span = prepared ? &fetch : NULL};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const uint64_t start = cpu->master_cycles;
    const Lufia2ExecutionResult result = Lufia2BattleFrameEnds(&memory, &state);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == end);
    assert(clock.index == count && !clock.remaining);
    assert(cpu->master_cycles - start <= reserve);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}

#endif

RecompReturn Lufia2TimedBattleWindow(CpuState *cpu, unsigned kind) {
    static const uint32_t entries[] = {0x81e503u, 0x81e542u, 0x81e570u};
    static const uint32_t returns[] = {0x81e541u, 0x81e56fu, 0x81e592u};
    const uint32_t entry = entries[kind];
    ActorBridgeFrame frame = {cpu->S, cpu->host_return_valid, UINT32_MAX};
    if (!cpu->ram || cpu->_flag_D || cpu->m_flag != (kind == 0u) ||
        (kind && cpu->DB != 0x7eu && cpu->DB != 0x7fu))
        return Lufia2BridgeFallback(cpu, &frame,
                                   cpu->PB == 1u ? entry & 0x7fffffu : entry);
    const unsigned bank = kind && cpu->DB == 0x7fu ? 0x10000u : 0u;
    const uint8_t *ram = cpu->ram + bank;
    const unsigned width = kind ? (ram[0x09fau] | (unsigned)ram[0x09fbu] << 8)
                                : (cpu->ram[0x09f2u] ? cpu->ram[0x09f2u] : 256u) - 1u;
    const unsigned fill_count = width > 0x8000u ? 1u : width + 1u;
    const unsigned rows = kind ? 0u : cpu->ram[0x09f3u];
    const unsigned start = kind ? cpu->Y : cpu->X;
    const unsigned end =
        kind == 2u ? start + 2u * width + 6u
                   : start + (kind ? 0u : (rows + 1u) * 64u) + 2u * (fill_count + 2u);
    const unsigned source =
        kind ? cpu->X : cpu->ram[0x09f4u] | (unsigned)cpu->ram[0x09f5u] << 8;
    const bool visible_ends = kind == 2u && g_snes && g_snes->vPos < 225u;
    const unsigned cycles = visible_ends ? 65u
                            : kind == 2u   ? 128u
                            : kind == 1u ? 128u + 24u * fill_count
                                         : 512u + 48u * fill_count + 96u * rows;
    const unsigned master = cycles * 8u;
    const unsigned room = master + 40u * (master / 1324u + 2u);
    const uint32_t range_end = kind ? returns[kind] + 1u : 0x81e593u;
    if (source < 0x8000u ||
        source > (kind == 2u ? 0xfffcu
                  : kind     ? 0xfffau
                             : 0xfff0u) ||
        !BattleWindowOutputSupported(start, end) ||
        !(visible_ends ? BattleWindowEndsBeamSupported(cpu, room)
                       : BattleQuietClockAllows(cpu, entry, range_end, 2u,
                           kind != 0u, room, Lufia2BattleFrameRowHookOwned)))
        return Lufia2BridgeFallback(cpu, &frame,
                                   cpu->PB == 1u ? entry & 0x7fffffu : entry);
    if (frame.hrv)
        frame.host_return_pc24 = Lufia2DecompFramePairedReturnPc(cpu, entry);
    BattleWindowClock clock = {0};
    clock.span.cpu = cpu;
    clock.span.bank = 0x810000u;
    clock.whole_window = kind == 0u;
    clock.fill_count = fill_count;
    clock.rows_left = rows;
    SetBattleWindowPhase(&clock, kind == 0u   ? WINDOW_SETUP
                                 : kind == 1u ? WINDOW_ROW_HEAD
                                              : WINDOW_SIDES);
    const Lufia2Memory memory = {BattleWindowRead, BattleWindowWrite, &clock, NULL,
                                 NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result =
        kind == 0u   ? Lufia2BattleWindow(&memory, &state)
        : kind == 1u ? Lufia2BattleFrameRow(&memory, &state)
                     : Lufia2BattleFrameEnds(&memory, &state);
    BeginFixedSpanOpcode(&clock.span);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == returns[kind]);
    assert(clock.span.index == clock.span.count && !clock.span.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_ROW_SPANS)
typedef struct BattleRowSpanClock {
    FixedSpanClock span;
    uint16_t counter;
    unsigned cells_left, opcodes, progress_mask;
} BattleRowSpanClock;

static void SetBattleRowCellClock(BattleRowSpanClock *clock) {
    CpuState *cpu = clock->span.cpu;
    clock->span = (FixedSpanClock){0};
    clock->span.cpu = cpu;
    clock->span.bank = 0x810000u;
    clock->span.timing = ((uint16_t)(clock->counter - 1u) & 0x8000u)
        ? battle_window_cell_last : battle_window_cell_more;
    clock->span.count = 5u;
}

static void PrepareBattleRowCell(BattleRowSpanClock *clock) {
    BeginFixedSpanOpcode(&clock->span);
    if (clock->span.index != clock->span.count)
        return;
    clock->progress_mask |= clock->span.progress_mask << clock->opcodes;
    clock->opcodes += 5u;
    --clock->counter;
    if (--clock->cells_left)
        SetBattleRowCellClock(clock);
}

static uint8_t BattleRowSpanRead(void *context, uint32_t address) {
    BattleRowSpanClock *clock = context;
    PrepareBattleRowCell(clock);
    return FixedSpanRead(&clock->span, address);
}

static void BattleRowSpanWrite(void *context, uint32_t address, uint8_t value) {
    BattleRowSpanClock *clock = context;
    PrepareBattleRowCell(clock);
    FixedSpanWrite(&clock->span, address, value);
}

static unsigned BattleRowSpanSize(const CpuState *cpu, uint32_t entry) {
    if (entry != 0x81e553u || (cpu->DB != 0x7eu && cpu->DB != 0x7fu) ||
        cpu->m_flag || cpu->x_flag ||
        (cpu->host_return_valid && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u) ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        !Lufia2BridgeTimedStepWindowSupported(cpu, entry, 0x1fffu, true,
            1363u, 1u) || g_snes->vPos >= 262u ||
        g_snes->dma->hdmaPendingInit ||
        !Lufia2DecompFrameRangeAllows(entry, entry + 10u,
            Lufia2BattleFrameRowHookOwned))
        return 0u;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return 0u;
    const unsigned bank = cpu->DB == 0x7fu ? 0x10000u : 0u;
    const uint16_t counter = cpu->ram[bank + 0x0a3cu] |
        (uint16_t)cpu->ram[bank + 0x0a3du] << 8;
    unsigned cells = counter > 0x8000u ? 1u : (unsigned)counter + 1u;
    if (cells > 6u)
        cells = 6u;
    const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u
        ? 1024u : 1364u;
    const uint64_t deadline = Lufia2DecompFrameReturnDeadline();
    while (cells) {
        const unsigned master = 22u * cells * 8u;
        const unsigned room = master + 40u * (master / 1324u + 2u);
        if (g_snes->hPos < fence && room < fence - g_snes->hPos &&
            cpu->master_cycles <= UINT64_MAX - room &&
            deadline - cpu->master_cycles >= room &&
            BattleWindowOutputSupported((unsigned)cpu->Y + 2u,
                (unsigned)cpu->Y + 2u + 2u * cells))
            return cells;
        --cells;
    }
    return 0u;
}

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_ROW_WINDOWS)
static unsigned BattleRowWindowSpanSize(const CpuState *cpu, uint32_t entry) {
    if (!Lufia2DecompOpcodeWindowReady())
        return 0u;
    const unsigned legacy = BattleRowSpanSize(cpu, entry);
    if (legacy)
        return legacy;
    if (entry != 0x81e553u || cpu != &g_cpu || cpu->PB != 0x81u ||
        cpu->m_flag || cpu->x_flag || cpu->D || cpu->_flag_D ||
        (cpu->DB != 0x7eu && cpu->DB != 0x7fu) ||
        (cpu->host_return_valid && cpu->host_return_valid != 2u &&
         cpu->host_return_valid != 3u) ||
        !Lufia2DecompOpcodeWindowReady() || !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, 208u, 0x1fffu, true, false))
        return 0u;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles) ||
        !Lufia2DecompFrameRangeAllows(entry, entry + 10u, Lufia2BattleFrameRowHookOwned))
        return 0u;
    const unsigned budget = Lufia2DecompFrameSpanBudget(entry, entry + 10u,
        Lufia2BattleFrameCellsHook);
    if (budget < 5u)
        return 0u;
    const unsigned bank = cpu->DB == 0x7fu ? 0x10000u : 0u;
    const uint16_t counter = cpu->ram[bank + 0x0a3cu] |
        (uint16_t)cpu->ram[bank + 0x0a3du] << 8;
    unsigned cells = counter > 0x8000u ? 1u : (unsigned)counter + 1u;
    if (cells > 6u)
        cells = 6u;
    if (cells > budget / 5u)
        cells = budget / 5u;
    for (; cells; --cells) {
        const unsigned room = 164u * cells + 48u;
        if (cpu->master_cycles <= UINT64_MAX - room &&
            Lufia2BridgeOpcodeWindowSupported(cpu, entry, room, 0x1fffu, true, false) &&
            BattleWindowOutputSupported((unsigned)cpu->Y + 2u,
                (unsigned)cpu->Y + 2u + 2u * cells))
            return cells;
    }
    return 0u;
}

#endif

void Lufia2BattleFrameCellsHook(CpuState *cpu, uint32_t entry) {
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_ROW_WINDOWS)
    const unsigned cells = BattleRowWindowSpanSize(cpu, entry);
#else
    const unsigned cells = BattleRowSpanSize(cpu, entry);
#endif
    if (!cells)
        return;
    const unsigned bank = cpu->DB == 0x7fu ? 0x10000u : 0u;
    BattleRowSpanClock clock = {0};
    clock.span.cpu = cpu;
    clock.counter = cpu->ram[bank + 0x0a3cu] |
        (uint16_t)cpu->ram[bank + 0x0a3du] << 8;
    clock.cells_left = cells;
    SetBattleRowCellClock(&clock);
    const Lufia2Memory memory = {
        BattleRowSpanRead, BattleRowSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result =
        Lufia2BattleFillFrameRowSpan(&memory, &state, entry, cells);
    while (clock.cells_left)
        PrepareBattleRowCell(&clock);
    assert(!clock.span.remaining && clock.opcodes == 5u * cells);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.opcodes, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_WINDOW_STEPS)
#include "lufia2/battle_window_steps.h"

static void ActorBridgeBattleWindowEnd(CpuState *cpu, uint32_t entry) {
    const bool finish = entry == 0x81e53eu;
    const uint32_t end = finish ? 0x81e541u : 0x81e53bu;
    const unsigned count = finish ? 2u : 4u;
    const unsigned reserve = 160u;
    if (cpu->m_flag || cpu->x_flag || !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve, 0x1ffeu, true, false) ||
        !Lufia2DecompFrameRangeAllows(entry, end, Lufia2BattleWindowStepHookOwned) ||
        Lufia2DecompFrameOwnedSpanBudget(entry, end, Lufia2BattleWindowStepHook) < count)
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return;
    static const uint8_t increments[] = {0xe8u, 0xe8u, 0xe8u, 0xe8u};
    static const uint8_t restore_bank[] = {0xe2u, 0x20u, 0xabu};
    const unsigned offset = (uint16_t)entry;
    const Cart *cart = g_snes->cart;
    if (cart->romSize < offset + end - entry ||
        Lufia2CodeDiffers(cart, offset, finish ? restore_bank : increments, end - entry))
        return;

    const FixedSpanOpcode *timing = finish ? battle_window_finish : battle_window_bottom_call;
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x810000u, .timing = timing, .count = count};
    if (finish) {
        cpu->DB = FixedSpanRead(&clock, ++cpu->S);
        cpu->m_flag = 1u;
        cpu->_flag_N = (cpu->DB & 0x80u) != 0u;
        cpu->_flag_Z = cpu->DB == 0u;
    } else {
        BeginFixedSpanOpcode(&clock);
        cpu->X = (uint16_t)(cpu->X + 4u);
        cpu->_flag_N = (cpu->X & 0x8000u) != 0u;
        cpu->_flag_Z = cpu->X == 0u;
    }
    assert(clock.index == clock.count && !clock.remaining);
    cpu_mirrors_to_p(cpu);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(end);
}

void Lufia2BattleWindowStepHook(CpuState *cpu, uint32_t entry) {
    if (entry == 0x81e537u || entry == 0x81e53eu) {
        ActorBridgeBattleWindowEnd(cpu, entry);
        return;
    }
    const bool begin = entry == 0x81e503u;
    if (!Lufia2BattleWindowStepHookOwned(entry, Lufia2BattleWindowStepHook) || cpu != &g_cpu ||
        cpu->PB != 0x81u || cpu->m_flag != begin || cpu->x_flag || cpu->D || cpu->_flag_D ||
        (!begin && cpu->DB != 0x7eu && cpu->DB != 0x7fu) ||
        !Lufia2DecompOpcodeWindowReady() || !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles)
        return;
    const unsigned reserve = begin ? 456u : entry == 0x81e542u ? 272u
        : entry == 0x81e55du ? 280u : entry == 0x81e527u ? 216u : 128u;
    const uint32_t end = begin ? 0x81e524u : entry == 0x81e542u ? 0x81e553u
        : entry == 0x81e55du ? 0x81e56fu : 0x81e537u;
    if (cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve, 0x1fffu, true, false) ||
        !Lufia2DecompFrameRangeAllows(entry, end, Lufia2BattleWindowStepHookOwned))
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return;
    const FixedSpanOpcode *plan;
    unsigned count;
    uint32_t stop;
    if (begin) {
        plan = battle_window_setup;
        count = LUFIA2_WINDOW_BEGIN_OPCODES;
        stop = end;
    } else if (entry == 0x81e542u || entry == 0x81e55du) {
        const bool head = entry == 0x81e542u;
        const unsigned output = (unsigned)cpu->Y + (head ? 0u : 2u);
        if (cpu->X < 0x8000u || cpu->X > 0xfffau ||
            !BattleWindowOutputSupported(output, output + 2u))
            return;
        plan = head ? battle_window_row_head : battle_window_row_tail;
        count = head ? LUFIA2_WINDOW_ROW_HEAD_OPCODES : LUFIA2_WINDOW_ROW_TAIL_OPCODES;
        stop = end;
    } else {
        const unsigned bank = cpu->DB == 0x7fu ? 0x10000u : 0u;
        const uint16_t rows = cpu->ram[bank + 0x09feu] |
            (uint16_t)cpu->ram[bank + 0x09ffu] << 8;
        const bool more = rows && rows <= 0x8000u;
        plan = more ? battle_window_top_more : battle_window_top_last;
        count = entry == 0x81e527u ? 8u : 2u;
        if (count == 2u)
            plan += 6u;
        stop = more ? 0x81e532u : 0x81e537u;
    }
    if (Lufia2DecompFrameOwnedSpanBudget(entry, end, Lufia2BattleWindowStepHook) < count)
        return;
    Lufia2DecompRomOpcodeSpan fetch;
    const unsigned bytes = begin ? 32u : entry == 0x81e542u ? 17u
        : entry == 0x81e55du ? 18u : entry == 0x81e527u ? 11u : 5u;
    const bool prepared = Lufia2DecompPrepareRomOpcodeSpan(cpu, entry, bytes, &fetch);
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x810000u, .timing = plan,
        .count = count, .opcode_span = prepared ? &fetch : NULL};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const uint64_t start = cpu->master_cycles;
    const Lufia2ExecutionResult result = Lufia2BattleWindowStep(&memory, &state, entry);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == stop);
    assert(clock.index == clock.count && !clock.remaining);
    assert(cpu->master_cycles - start <= reserve);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}

#endif

static const FixedSpanOpcode battle_digits_setup[] = {
    {0xe808u, 2u, 3u, 1u}, {0xe80au, 2u, 3u, 1u}, {0xe80cu, 2u, 3u, 1u}};
static const FixedSpanOpcode battle_digits_hundreds[] = {
    {0xe80eu, 2u, 3u, 0u}, {0xe810u, 1u, 2u, 0u}, {0xe811u, 1u, 2u, 0u},
    {0xe812u, 3u, 3u, 0u}, {0xe815u, 2u, 2u, 0u}, {0xe817u, 1u, 2u, 0u},
    {0xe818u, 2u, 3u, 0u}, {0xe81au, 3u, 6u, 2u}, {0xe81du, 2u, 3u, 0u}};
static const FixedSpanOpcode battle_digits_hundreds_done[] = {{0xe80eu, 2u, 3u, 0u},
                                                              {0xe810u, 1u, 2u, 0u},
                                                              {0xe811u, 1u, 2u, 0u},
                                                              {0xe812u, 3u, 3u, 0u},
                                                              {0xe815u, 2u, 3u, 0u}};
static const FixedSpanOpcode battle_digits_tens[] = {
    {0xe81fu, 1u, 2u, 0u}, {0xe820u, 1u, 2u, 0u}, {0xe821u, 3u, 3u, 0u},
    {0xe824u, 2u, 2u, 0u}, {0xe826u, 1u, 2u, 0u}, {0xe827u, 2u, 3u, 0u},
    {0xe829u, 2u, 5u, 2u}, {0xe82bu, 2u, 3u, 0u}, {0xe82du, 2u, 3u, 0u}};
static const FixedSpanOpcode battle_digits_finish[] = {
    {0xe81fu, 1u, 2u, 0u}, {0xe820u, 1u, 2u, 0u}, {0xe821u, 3u, 3u, 0u},
    {0xe824u, 2u, 3u, 0u}, {0xe82fu, 1u, 2u, 0u}, {0xe830u, 2u, 3u, 0u},
    {0xe832u, 2u, 3u, 1u}, {0xe834u, 1u, 6u, 2u}};

bool Lufia2DecimalDigitsHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
#if defined(LUFIA2_HAVE_NATIVE_DECIMAL_DIGITS_STEPS)
    return (pc == 0x81e808u || pc == 0x81e80eu || pc == 0x81e81fu || pc == 0x81e82fu) &&
        hook == Lufia2DecimalDigitsStepHook;
#else
    (void)pc;
    (void)hook;
    return false;
#endif
}

typedef enum BattleDigitsPhase {
    DIGITS_SETUP,
    DIGITS_HUNDREDS,
    DIGITS_HUNDREDS_DONE,
    DIGITS_TENS,
    DIGITS_FINISH
} BattleDigitsPhase;

typedef struct BattleDigitsClock {
    FixedSpanClock span;
    BattleDigitsPhase phase;
    unsigned hundreds_left, tens_left;
    bool inline_return;
} BattleDigitsClock;

static void SetBattleDigitsPhase(BattleDigitsClock *clock, BattleDigitsPhase phase) {
    static const struct {
        const FixedSpanOpcode *timing;
        unsigned count;
    } phases[] = {{battle_digits_setup, 3u},
                  {battle_digits_hundreds, 9u},
                  {battle_digits_hundreds_done, 5u},
                  {battle_digits_tens, 9u},
                  {battle_digits_finish, 7u}};
    clock->phase = phase;
    clock->span.timing = phases[phase].timing;
    clock->span.count =
        phases[phase].count + (phase == DIGITS_FINISH && clock->inline_return);
    clock->span.index = 0u;
}

static void PrepareBattleDigitsAccess(BattleDigitsClock *clock) {
    for (;;) {
        BeginFixedSpanOpcode(&clock->span);
        if (clock->span.index != clock->span.count || clock->span.remaining)
            return;
        BattleDigitsPhase next;
        if (clock->phase == DIGITS_SETUP) {
            next = clock->hundreds_left ? DIGITS_HUNDREDS : DIGITS_HUNDREDS_DONE;
        } else if (clock->phase == DIGITS_HUNDREDS) {
            next = --clock->hundreds_left ? DIGITS_HUNDREDS : DIGITS_HUNDREDS_DONE;
        } else if (clock->phase == DIGITS_HUNDREDS_DONE) {
            next = clock->tens_left ? DIGITS_TENS : DIGITS_FINISH;
        } else {
            assert(clock->phase == DIGITS_TENS);
            next = --clock->tens_left ? DIGITS_TENS : DIGITS_FINISH;
        }
        SetBattleDigitsPhase(clock, next);
    }
}

static uint8_t BattleDigitsRead(void *context, uint32_t address) {
    BattleDigitsClock *clock = context;
    PrepareBattleDigitsAccess(clock);
    return FixedSpanRead(&clock->span, address);
}

static void BattleDigitsWrite(void *context, uint32_t address, uint8_t value) {
    BattleDigitsClock *clock = context;
    PrepareBattleDigitsAccess(clock);
    FixedSpanWrite(&clock->span, address, value);
}

static void BeginBattleDigits(BattleDigitsClock *clock, CpuState *cpu,
                              unsigned hundreds, unsigned tens, bool inline_return) {
    *clock = (BattleDigitsClock){0};
    clock->span.cpu = cpu;
    clock->span.bank = 0x810000u;
    clock->hundreds_left = hundreds;
    clock->tens_left = tens;
    clock->inline_return = inline_return;
    SetBattleDigitsPhase(clock, DIGITS_SETUP);
}

#if defined(LUFIA2_HAVE_NATIVE_DECIMAL_DIGITS_STEPS)
#include "lufia2/decimal_digits_steps.h"

enum { DECIMAL_DIGITS_MAX_SPAN = 3u + LUFIA2_DECIMAL_DIGITS_STEP_MAX_OPCODES };
_Static_assert(DECIMAL_DIGITS_MAX_SPAN <= 32u, "Decimal digit progress mask");

static unsigned PrepareDecimalDigitClock(const CpuState *cpu, uint32_t entry,
    FixedSpanOpcode *timing, uint32_t *next) {
    const FixedSpanOpcode *source;
    unsigned count;
    if (entry == 0x81e808u) {
        source = battle_digits_setup;
        count = 3u;
        *next = 0x81e80eu;
    } else if (entry == 0x81e80eu) {
        const bool counted = cpu->X >= 100u;
        source = counted ? battle_digits_hundreds : battle_digits_hundreds_done;
        count = counted ? 9u : 5u;
        *next = counted ? 0x81e80eu : 0x81e81fu;
    } else if (entry == 0x81e81fu) {
        const bool counted = cpu->X >= 10u;
        source = counted ? battle_digits_tens : battle_digits_finish;
        count = counted ? 9u : 4u;
        *next = counted ? 0x81e81fu : 0x81e82fu;
    } else {
        source = battle_digits_finish + 4u;
        count = 3u;
        *next = 0x81e834u;
    }
    memcpy(timing, source, count * sizeof timing[0]);
    return count;
}

void Lufia2DecimalDigitsStepHook(CpuState *cpu, uint32_t entry) {
    const bool byte_accumulator = entry == 0x81e808u || entry == 0x81e80eu;
    if (!Lufia2DecimalDigitsHookOwned(entry, Lufia2DecimalDigitsStepHook) || cpu != &g_cpu ||
        cpu->PB != 0x81u || cpu->D || cpu->_flag_D || cpu->x_flag ||
        cpu->m_flag != byte_accumulator ||
        (cpu->DB != 0x7eu && cpu->DB != 0x7fu && (cpu->DB & 0x7fu) >= 0x40u) ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles)
        return;
    FixedSpanOpcode timing[DECIMAL_DIGITS_MAX_SPAN];
    uint32_t next;
    unsigned count = PrepareDecimalDigitClock(cpu, entry, timing, &next);
    const unsigned first_count = count;
    unsigned phases = entry == 0x81e808u ? 2u : 1u;
    unsigned reserve = 0u;
    uint32_t fence = 0u;
    for (; phases; --phases) {
        const bool combined = phases == 2u;
        reserve = combined ? 352u : entry == 0x81e808u || entry == 0x81e82fu ? 128u : 256u;
        fence = entry == 0x81e808u ? (combined ? 0x81e81fu : 0x81e80eu)
            : entry == 0x81e80eu ? 0x81e81fu : entry == 0x81e81fu ? 0x81e82fu : 0x81e834u;
        count = first_count;
        if (combined)
            count += PrepareDecimalDigitClock(cpu, 0x81e80eu, timing + count, &next);
        else
            (void)PrepareDecimalDigitClock(cpu, entry, timing, &next);
        if (cpu->master_cycles > UINT64_MAX - reserve ||
            !Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve, 0x1fffu, true, false) ||
            !Lufia2DecompFrameRangeAllows(entry, fence, Lufia2DecimalDigitsHookOwned))
            continue;
        const unsigned budget = combined
            ? Lufia2DecompFrameOwnedSpanBudget(entry, fence, Lufia2DecimalDigitsStepHook)
            : Lufia2DecompFrameSpanBudget(entry, fence, Lufia2DecimalDigitsStepHook);
        if (budget >= count)
            break;
    }
    if (!phases)
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return;
    Lufia2DecompRomOpcodeSpan fetch;
    const bool prepared = Lufia2DecompPrepareRomOpcodeSpan(cpu, entry,
        (unsigned)(fence - entry), &fetch);
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x810000u, .timing = timing,
        .count = count, .opcode_span = prepared ? &fetch : NULL};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const uint64_t start = cpu->master_cycles;
    Lufia2ExecutionResult result = Lufia2DecimalDigitsStep(&memory, &state, entry);
    if (phases == 2u)
        result = Lufia2DecimalDigitsStep(&memory, &state, result.pc);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == next);
    assert(clock.index == count && !clock.remaining);
    assert(cpu->master_cycles - start <= reserve);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}

#endif

RecompReturn Lufia2TimedBattleDigits(CpuState *cpu) {
    const uint32_t entry = 0x81e808u;
    ActorBridgeFrame frame = {cpu->S, cpu->host_return_valid, UINT32_MAX};
    const unsigned hundreds = cpu->X / 100u;
    const unsigned tens = (cpu->X % 100u) / 10u;
    const unsigned master = 8u * (64u + 28u * (hundreds + tens));
    const unsigned room = master + 40u * (master / 1324u + 2u);
    if (cpu->D || cpu->_flag_D || cpu->m_flag != 1u ||
        (cpu->DB != 0x7eu && cpu->DB != 0x7fu && (cpu->DB & 0x7fu) >= 0x40u) ||
        !BattleQuietClockAllows(cpu, entry, 0x81e835u, 2u, false, room, Lufia2DecimalDigitsHookOwned))
        return Lufia2BridgeFallback(cpu, &frame, cpu->PB == 1u ? 0x01e808u : entry);
    if (frame.hrv)
        frame.host_return_pc24 = Lufia2DecompFramePairedReturnPc(cpu, entry);
    BattleDigitsClock clock;
    BeginBattleDigits(&clock, cpu, hundreds, tens, false);
    const Lufia2Memory memory = {BattleDigitsRead, BattleDigitsWrite, &clock, NULL,
                                 NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2DecimalDigits3(&memory, &state);
    BeginFixedSpanOpcode(&clock.span);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == 0x81e834u);
    assert(clock.phase == DIGITS_FINISH && clock.span.index == clock.span.count &&
           !clock.span.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}

enum { BATTLE_MULTIPLY_CYCLE_LIMIT = 128u, BATTLE_DIVIDE_CYCLE_LIMIT = 512u };

static const FixedSpanOpcode battle_multiply_steps[] = {
    {0x834cu, 1u, 3u, 1u}, {0x834du, 1u, 4u, 2u}, {0x834eu, 1u, 3u, 1u},
    {0x834fu, 2u, 3u, 0u}, {0x8351u, 2u, 3u, 1u}, {0x8353u, 2u, 3u, 1u},
    {0x8355u, 3u, 4u, 1u}, {0x8358u, 2u, 3u, 1u}, {0x835au, 3u, 4u, 1u},
    {0x835du, 2u, 3u, 1u}, {0x835fu, 1u, 3u, 0u}, {0x8360u, 2u, 3u, 1u},
    {0x8362u, 2u, 3u, 0u}, {0x8364u, 3u, 5u, 2u}, {0x8367u, 3u, 5u, 2u},
    {0x836au, 2u, 4u, 2u}, {0x836cu, 2u, 4u, 2u}, {0x836eu, 1u, 2u, 0u},
    {0x836fu, 3u, 5u, 2u}, {0x8372u, 2u, 4u, 2u}, {0x8374u, 1u, 4u, 1u},
    {0x8375u, 1u, 5u, 2u}, {0x8376u, 1u, 4u, 1u}, {0x8377u, 1u, 6u, 3u}};

bool Lufia2BattleMultiplyHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_MULTIPLY_WINDOW)
    return pc == 0x80834cu && hook == Lufia2BattleMultiplyWindowHook;
#else
    (void)pc;
    (void)hook;
    return false;
#endif
}

static void BeginBattleMultiply(FixedSpanClock *clock, CpuState *cpu,
                                bool inline_return) {
    *clock = (FixedSpanClock){0};
    clock->cpu = cpu;
    clock->bank = 0x800000u;
    clock->timing = battle_multiply_steps;
    clock->count =
        sizeof battle_multiply_steps / sizeof(FixedSpanOpcode) - !inline_return;
}

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_MULTIPLY_WINDOW)
typedef struct BattleMultiplyWindowClock {
    FixedSpanClock span;
    uint32_t word_address;
    uint16_t word;
    bool read_high, write_high;
} BattleMultiplyWindowClock;
// Keep register word transactions through the model's byte callbacks.
static void CompleteMultiplyWordByte(BattleMultiplyWindowClock *clock, uint32_t address) {
    clock->span.data_master += cpu_region_speed(address);
    if (!--clock->span.remaining)
        FinishFixedSpanOpcode(&clock->span);
}

static uint8_t BattleMultiplyWindowRead(void *context, uint32_t address) {
    BattleMultiplyWindowClock *clock = context;
    BeginFixedSpanOpcode(&clock->span);
    if (clock->read_high) {
        assert(address == clock->word_address + 1u && clock->span.remaining == 1u);
        clock->read_high = false;
        CompleteMultiplyWordByte(clock, address);
        return (uint8_t)(clock->word >> 8u);
    }
    if ((uint16_t)address == 0x4216u && clock->span.remaining == 2u) {
        bool progress = false;
        clock->word = Lufia2DecompFrameReturnReadWord(
            clock->span.cpu, address, address + 1u, &progress);
        clock->word_address = address;
        clock->read_high = true;
        clock->span.progress |= progress;
        CompleteMultiplyWordByte(clock, address);
        return (uint8_t)clock->word;
    }
    return FixedSpanRead(&clock->span, address);
}

static void BattleMultiplyWindowWrite(void *context, uint32_t address, uint8_t value) {
    BattleMultiplyWindowClock *clock = context;
    BeginFixedSpanOpcode(&clock->span);
    if (clock->write_high) {
        assert(address == clock->word_address + 1u && clock->span.remaining == 1u);
        bool progress = false;
        Lufia2DecompFrameReturnWriteWord(clock->span.cpu, clock->word_address, address,
            clock->word | ((uint16_t)value << 8u), &progress);
        clock->span.progress |= progress;
        clock->write_high = false;
        CompleteMultiplyWordByte(clock, address);
        return;
    }
    if ((uint16_t)address == 0x4202u && clock->span.remaining == 2u) {
        clock->word = value;
        clock->word_address = address;
        clock->write_high = true;
        CompleteMultiplyWordByte(clock, address);
        return;
    }
    FixedSpanWrite(&clock->span, address, value);
}

void Lufia2BattleMultiplyWindowHook(CpuState *cpu, uint32_t entry) {
    enum { MULTIPLY_WINDOW_BUDGET = 1104u };
    const unsigned count = sizeof battle_multiply_steps / sizeof battle_multiply_steps[0] - 1u;
    if (!Lufia2BattleMultiplyHookOwned(entry, Lufia2BattleMultiplyWindowHook) || cpu != &g_cpu ||
        cpu->PB != 0x80u || cpu->D || cpu->_flag_D || cpu->m_flag != 1u || cpu->x_flag ||
        (cpu->DB & 0x7fu) >= 0x40u || !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, MULTIPLY_WINDOW_BUDGET, 0x1fffu, false, false) ||
        !Lufia2DecompFrameRangeAllows(entry, 0x808377u, Lufia2BattleMultiplyHookOwned) ||
        Lufia2DecompFrameSpanBudget(entry, 0x808377u, Lufia2BattleMultiplyWindowHook) < count)
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return;
    Lufia2DecompRomOpcodeSpan fetch;
    const bool prepared = Lufia2DecompPrepareRomOpcodeSpan(cpu, entry, 32u, &fetch);
    BattleMultiplyWindowClock clock = {0};
    BeginBattleMultiply(&clock.span, cpu, false);
    clock.span.opcode_span = prepared ? &fetch : NULL;
    const Lufia2Memory memory = {
        BattleMultiplyWindowRead, BattleMultiplyWindowWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const uint64_t start = cpu->master_cycles;
    const Lufia2ExecutionResult result = Lufia2Multiply16By8(&memory, &state);
    BeginFixedSpanOpcode(&clock.span);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == 0x808377u);
    assert(clock.span.index == count && !clock.span.remaining &&
        !clock.read_high && !clock.write_high);
    assert(cpu->master_cycles - start <= MULTIPLY_WINDOW_BUDGET);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.span.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}

#endif

RecompReturn Lufia2TimedBattleMultiply(CpuState *cpu) {
    const uint32_t entry = 0x80834cu;
    ActorBridgeFrame frame = {cpu->S, cpu->host_return_valid, UINT32_MAX};
    const unsigned master = BATTLE_MULTIPLY_CYCLE_LIMIT * 8u;
    const unsigned room = master + 40u * (master / 1324u + 2u);
    if (cpu->D || cpu->_flag_D || cpu->m_flag != 1u || (cpu->DB & 0x7fu) >= 0x40u ||
        !BattleQuietClockAllows(cpu, entry, 0x808378u, 3u, false, room, Lufia2BattleMultiplyHookOwned))
        return Lufia2BridgeFallback(cpu, &frame, cpu->PB == 0u ? 0x00834cu : entry);
    if (frame.hrv)
        frame.host_return_pc24 = Lufia2DecompFramePairedReturnPc(cpu, entry);
    FixedSpanClock clock;
    BeginBattleMultiply(&clock, cpu, false);
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2Multiply16By8(&memory, &state);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == 0x808377u);
    assert(clock.index == clock.count && !clock.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    return Lufia2BridgeReturnTimedLongCall(cpu, &frame, result.pc);
}

typedef enum BattleDividePhase {
    DIVIDE_BEGIN,
    DIVIDE_SHIFT,
    DIVIDE_COMPARE,
    DIVIDE_SUBTRACT_CARRY,
    DIVIDE_SUBTRACT_COMPARE,
    DIVIDE_SKIP,
    DIVIDE_FINISH
} BattleDividePhase;

typedef struct BattleDivideClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[3];
    Lufia2CpuState *state;
    BattleDividePhase phase;
    unsigned bit;
    bool inline_return;
} BattleDivideClock;

static void SetBattleDividePhase(BattleDivideClock *clock, BattleDividePhase phase) {
    const uint16_t base = (uint16_t)(0x837eu + clock->bit * 13u);
    FixedSpanOpcode *plan = clock->timing;
    unsigned count;
    switch (phase) {
    case DIVIDE_BEGIN:
        plan[0] = (FixedSpanOpcode){0x8378u, 1u, 3u, 1u};
        plan[1] = (FixedSpanOpcode){0x8379u, 2u, 3u, 0u};
        plan[2] = (FixedSpanOpcode){0x837bu, 3u, 3u, 0u};
        count = 3u;
        break;
    case DIVIDE_SHIFT:
        plan[0] = (FixedSpanOpcode){base, 2u, 7u, 4u};
        plan[1] = (FixedSpanOpcode){base + 2u, 1u, 2u, 0u};
        count = 2u;
        break;
    case DIVIDE_COMPARE:
        plan[0] = (FixedSpanOpcode){base + 3u, 2u, 2u, 0u};
        plan[1] = (FixedSpanOpcode){base + 5u, 2u, 4u, 2u};
        count = 2u;
        break;
    case DIVIDE_SUBTRACT_CARRY:
    case DIVIDE_SUBTRACT_COMPARE:
        plan[0] =
            (FixedSpanOpcode){phase == DIVIDE_SUBTRACT_CARRY ? base + 3u : base + 7u,
                              2u, phase == DIVIDE_SUBTRACT_CARRY ? 3u : 2u, 0u};
        plan[1] = (FixedSpanOpcode){base + 9u, 2u, 4u, 2u};
        plan[2] = (FixedSpanOpcode){base + 11u, 2u, 7u, 4u};
        count = 3u;
        break;
    case DIVIDE_SKIP:
        plan[0] = (FixedSpanOpcode){base + 7u, 2u, 3u, 0u};
        count = 1u;
        break;
    default:
        assert(phase == DIVIDE_FINISH);
        plan[0] = (FixedSpanOpcode){0x844eu, 1u, 4u, 1u};
        plan[1] = (FixedSpanOpcode){0x844fu, 1u, 6u, 3u};
        count = clock->inline_return ? 2u : 1u;
        break;
    }
    clock->phase = phase;
    clock->span.timing = clock->timing;
    clock->span.count = count;
    clock->span.index = 0u;
}

static void PrepareBattleDivideAccess(BattleDivideClock *clock) {
    for (;;) {
        BeginFixedSpanOpcode(&clock->span);
        if (clock->span.index != clock->span.count || clock->span.remaining)
            return;
        BattleDividePhase next;
        if (clock->phase == DIVIDE_BEGIN) {
            next = DIVIDE_SHIFT;
        } else if (clock->phase == DIVIDE_SHIFT) {
            next = clock->state->carry ? DIVIDE_SUBTRACT_CARRY : DIVIDE_COMPARE;
        } else if (clock->phase == DIVIDE_COMPARE) {
            next = clock->state->carry ? DIVIDE_SUBTRACT_COMPARE : DIVIDE_SKIP;
        } else {
            assert(clock->phase == DIVIDE_SKIP ||
                   clock->phase == DIVIDE_SUBTRACT_CARRY ||
                   clock->phase == DIVIDE_SUBTRACT_COMPARE);
            next = ++clock->bit == 16u ? DIVIDE_FINISH : DIVIDE_SHIFT;
        }
        SetBattleDividePhase(clock, next);
    }
}

static uint8_t BattleDivideRead(void *context, uint32_t address) {
    BattleDivideClock *clock = context;
    PrepareBattleDivideAccess(clock);
    return FixedSpanRead(&clock->span, address);
}

static void BattleDivideWrite(void *context, uint32_t address, uint8_t value) {
    BattleDivideClock *clock = context;
    PrepareBattleDivideAccess(clock);
    FixedSpanWrite(&clock->span, address, value);
}

static void BeginBattleDivide(BattleDivideClock *clock, CpuState *cpu,
                              Lufia2CpuState *state, bool inline_return) {
    *clock = (BattleDivideClock){0};
    clock->span.cpu = cpu;
    clock->span.bank = 0x800000u;
    clock->state = state;
    clock->inline_return = inline_return;
    SetBattleDividePhase(clock, DIVIDE_BEGIN);
}

#if defined(LUFIA2_HAVE_NATIVE_DIVIDE_BIT_SPANS)
#include "lufia2/math_steps.h"

enum { DIVIDE_SPAN_OPCODES = LUFIA2_DIVIDE_SPAN_MAX_BITS * LUFIA2_DIVIDE_BIT_MAX_OPCODES };
_Static_assert(DIVIDE_SPAN_OPCODES <= 32u, "Division progress mask");

typedef struct DivideBitClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[DIVIDE_SPAN_OPCODES];
    Lufia2CpuState *state;
    BattleDividePhase phase;
    unsigned bit;
    unsigned end_bit;
} DivideBitClock;

static void AppendDivideBitPhase(DivideBitClock *clock, BattleDividePhase phase) {
    BattleDivideClock plan = {.bit = clock->bit};
    SetBattleDividePhase(&plan, phase);
    assert(clock->span.count + plan.span.count <= DIVIDE_SPAN_OPCODES);
    for (unsigned i = 0u; i < plan.span.count; ++i)
        clock->timing[clock->span.count++] = plan.timing[i];
    clock->phase = phase;
}

static void PrepareDivideBitAccess(DivideBitClock *clock) {
    for (;;) {
        BeginFixedSpanOpcode(&clock->span);
        if (clock->span.index != clock->span.count || clock->span.remaining)
            return;
        BattleDividePhase next;
        if (clock->phase == DIVIDE_SHIFT)
            next = clock->state->carry ? DIVIDE_SUBTRACT_CARRY : DIVIDE_COMPARE;
        else if (clock->phase == DIVIDE_COMPARE)
            next = clock->state->carry ? DIVIDE_SUBTRACT_COMPARE : DIVIDE_SKIP;
        else {
            assert(clock->phase == DIVIDE_SKIP ||
                clock->phase == DIVIDE_SUBTRACT_CARRY ||
                clock->phase == DIVIDE_SUBTRACT_COMPARE);
            if (++clock->bit == clock->end_bit)
                return;
            next = DIVIDE_SHIFT;
        }
        AppendDivideBitPhase(clock, next);
    }
}

static uint8_t DivideBitRead(void *context, uint32_t address) {
    DivideBitClock *clock = context;
    PrepareDivideBitAccess(clock);
    return FixedSpanRead(&clock->span, address);
}

static void DivideBitWrite(void *context, uint32_t address, uint8_t value) {
    DivideBitClock *clock = context;
    PrepareDivideBitAccess(clock);
    FixedSpanWrite(&clock->span, address, value);
}

void Lufia2DivideBitSpanHook(CpuState *cpu, uint32_t entry) {
    if (!Lufia2DivideBitHookOwned(entry, Lufia2DivideBitSpanHook) || cpu != &g_cpu ||
        cpu->PB != 0x80u || cpu->m_flag || cpu->D || cpu->_flag_D ||
        !Lufia2DecompOpcodeWindowReady() || !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles)
        return;
    const unsigned first_bit = (entry - 0x80837eu) / 13u;
    unsigned bits = first_bit < 15u ? LUFIA2_DIVIDE_SPAN_MAX_BITS : 1u;
    for (; bits; --bits) {
        const unsigned reserve = bits == 2u ? 480u : 264u;
        const uint32_t end = entry + bits * 13u;
        if (cpu->master_cycles <= UINT64_MAX - reserve &&
            Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve, 0x1fffu, true, false) &&
            Lufia2DecompFrameRangeAllows(entry, end, Lufia2DivideBitHookOwned) &&
            Lufia2DecompFrameOwnedSpanBudget(entry, end, Lufia2DivideBitSpanHook) >=
                bits * LUFIA2_DIVIDE_BIT_MAX_OPCODES)
            break;
    }
    if (!bits)
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return;
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    Lufia2DecompRomOpcodeSpan fetch;
    const bool prepared = Lufia2DecompPrepareRomOpcodeSpan(cpu, entry, bits * 13u, &fetch);
    DivideBitClock clock = {.span = {.cpu = cpu, .bank = 0x800000u,
        .opcode_span = prepared ? &fetch : NULL}, .state = &state,
        .bit = first_bit, .end_bit = first_bit + bits};
    clock.span.timing = clock.timing;
    AppendDivideBitPhase(&clock, DIVIDE_SHIFT);
    const Lufia2Memory memory = {DivideBitRead, DivideBitWrite, &clock, NULL, NULL};
    const uint64_t start = cpu->master_cycles;
    const Lufia2ExecutionResult result = Lufia2DivideBitSpan(&memory, &state, entry, bits);
    PrepareDivideBitAccess(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && result.pc == entry + bits * 13u);
    assert(clock.bit == clock.end_bit && clock.span.index == clock.span.count &&
        !clock.span.remaining);
    assert(cpu->master_cycles - start <= (bits == 2u ? 480u : 264u));
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.span.count, clock.span.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}

#endif

RecompReturn Lufia2TimedBattleDivide(CpuState *cpu) {
    const uint32_t entry = 0x808378u;
    ActorBridgeFrame frame = {cpu->S, cpu->host_return_valid, UINT32_MAX};
    const unsigned master = BATTLE_DIVIDE_CYCLE_LIMIT * 8u;
    const unsigned room = master + 40u * (master / 1324u + 2u);
    if (cpu->D || cpu->_flag_D ||
#if defined(LUFIA2_HAVE_NATIVE_DIVIDE_BIT_SPANS)
        !BattleQuietClockAllows(cpu, entry, 0x808450u, 3u, true, room, Lufia2DivideBitHookOwned))
#else
        !BattleQuietClockSupported(cpu, entry, 0x808450u, 3u, true, room))
#endif
        return Lufia2BridgeFallback(cpu, &frame, cpu->PB == 0u ? 0x008378u : entry);
    if (frame.hrv)
        frame.host_return_pc24 = Lufia2DecompFramePairedReturnPc(cpu, entry);
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    BattleDivideClock clock;
    BeginBattleDivide(&clock, cpu, &state, false);
    const Lufia2Memory memory = {BattleDivideRead, BattleDivideWrite, &clock, NULL,
                                 NULL};
    const Lufia2ExecutionResult result = Lufia2Divide16(&memory, &state);
    BeginFixedSpanOpcode(&clock.span);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == 0x80844fu);
    assert(clock.phase == DIVIDE_FINISH && clock.span.index == clock.span.count &&
           !clock.span.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    return Lufia2BridgeReturnTimedLongCall(cpu, &frame, result.pc);
}

static const FixedSpanOpcode status_digits_begin[] = {
    {0xe2c8u, 1u, 4u, 2u}, {0xe2c9u, 2u, 3u, 1u}, {0xe2cbu, 3u, 6u, 1u},
    {0xe2ceu, 1u, 2u, 0u}, {0xe2cfu, 3u, 6u, 1u}, {0xe2d2u, 2u, 4u, 2u},
    {0xe2d4u, 3u, 3u, 0u}, {0xe2d7u, 2u, 3u, 0u}, {0xe2dcu, 3u, 6u, 2u}};
static const FixedSpanOpcode status_digits_clamped[] = {
    {0xe2c8u, 1u, 4u, 2u}, {0xe2c9u, 2u, 3u, 1u}, {0xe2cbu, 3u, 6u, 1u},
    {0xe2ceu, 1u, 2u, 0u}, {0xe2cfu, 3u, 6u, 1u}, {0xe2d2u, 2u, 4u, 2u},
    {0xe2d4u, 3u, 3u, 0u}, {0xe2d7u, 2u, 2u, 0u}, {0xe2d9u, 3u, 3u, 0u},
    {0xe2dcu, 3u, 6u, 2u}};
static const FixedSpanOpcode status_digits_hundreds[] = {
    {0xe2dfu, 1u, 2u, 0u}, {0xe2e0u, 3u, 6u, 1u}, {0xe2e3u, 3u, 6u, 1u},
    {0xe2e6u, 2u, 3u, 1u}, {0xe2e8u, 2u, 3u, 0u}, {0xe2f0u, 1u, 2u, 0u},
    {0xe2f1u, 2u, 2u, 0u}, {0xe2f3u, 3u, 6u, 1u}, {0xe2f6u, 2u, 3u, 1u},
    {0xe2f8u, 1u, 2u, 0u}, {0xe2f9u, 2u, 2u, 0u}, {0xe2fbu, 3u, 6u, 1u},
    {0xe2feu, 2u, 3u, 1u}, {0xe300u, 1u, 2u, 0u}, {0xe301u, 2u, 2u, 0u},
    {0xe303u, 3u, 6u, 1u}, {0xe306u, 1u, 5u, 2u}};
static const FixedSpanOpcode status_digits_tens[] = {
    {0xe2dfu, 1u, 2u, 0u}, {0xe2e0u, 3u, 6u, 1u}, {0xe2e3u, 3u, 6u, 1u},
    {0xe2e6u, 2u, 3u, 1u}, {0xe2e8u, 2u, 2u, 0u}, {0xe2eau, 2u, 3u, 1u},
    {0xe2ecu, 2u, 3u, 0u}, {0xe2f8u, 1u, 2u, 0u}, {0xe2f9u, 2u, 2u, 0u},
    {0xe2fbu, 3u, 6u, 1u}, {0xe2feu, 2u, 3u, 1u}, {0xe300u, 1u, 2u, 0u},
    {0xe301u, 2u, 2u, 0u}, {0xe303u, 3u, 6u, 1u}, {0xe306u, 1u, 5u, 2u}};
static const FixedSpanOpcode status_digits_ones[] = {
    {0xe2dfu, 1u, 2u, 0u}, {0xe2e0u, 3u, 6u, 1u}, {0xe2e3u, 3u, 6u, 1u},
    {0xe2e6u, 2u, 3u, 1u}, {0xe2e8u, 2u, 2u, 0u}, {0xe2eau, 2u, 3u, 1u},
    {0xe2ecu, 2u, 2u, 0u}, {0xe2eeu, 2u, 3u, 0u}, {0xe2feu, 2u, 3u, 1u},
    {0xe300u, 1u, 2u, 0u}, {0xe301u, 2u, 2u, 0u}, {0xe303u, 3u, 6u, 1u},
    {0xe306u, 1u, 5u, 2u}};

typedef enum StatusDigitsPhase {
    STATUS_DIGITS_BEGIN,
    STATUS_DIGITS_CHILD,
    STATUS_DIGITS_END
} StatusDigitsPhase;
typedef struct StatusDigitsClock {
    FixedSpanClock span;
    BattleDigitsClock digits;
    StatusDigitsPhase phase;
    unsigned value;
} StatusDigitsClock;

static FixedSpanClock *PrepareStatusDigitsAccess(StatusDigitsClock *clock) {
    if (clock->phase == STATUS_DIGITS_BEGIN) {
        BeginFixedSpanOpcode(&clock->span);
        if (clock->span.index != clock->span.count || clock->span.remaining)
            return &clock->span;
        BeginBattleDigits(&clock->digits, clock->span.cpu, clock->value / 100u,
                          (clock->value % 100u) / 10u, true);
        clock->phase = STATUS_DIGITS_CHILD;
    }
    if (clock->phase == STATUS_DIGITS_CHILD) {
        BeginFixedSpanOpcode(&clock->digits.span);
        if (clock->digits.phase != DIGITS_FINISH ||
            clock->digits.span.index != clock->digits.span.count ||
            clock->digits.span.remaining) {
            PrepareBattleDigitsAccess(&clock->digits);
            return &clock->digits.span;
        }
        clock->phase = STATUS_DIGITS_END;
        clock->span.index = 0u;
        clock->span.timing = clock->value >= 100u  ? status_digits_hundreds
                             : clock->value >= 10u ? status_digits_tens
                                                   : status_digits_ones;
        clock->span.count = clock->value >= 100u  ? 17u
                            : clock->value >= 10u ? 15u
                                                  : 13u;
    }
    return &clock->span;
}

static uint8_t StatusDigitsRead(void *context, uint32_t address) {
    return FixedSpanRead(PrepareStatusDigitsAccess(context), address);
}

static void StatusDigitsWrite(void *context, uint32_t address, uint8_t value) {
    FixedSpanWrite(PrepareStatusDigitsAccess(context), address, value);
}

static void BeginStatusDigits(StatusDigitsClock *clock, CpuState *cpu, unsigned input) {
    *clock = (StatusDigitsClock){0};
    clock->span.cpu = cpu;
    clock->span.bank = 0x810000u;
    clock->span.timing = input >= 1000u ? status_digits_clamped : status_digits_begin;
    clock->span.count = input >= 1000u ? 10u : 9u;
    clock->value = input >= 1000u ? 999u : input;
}

RecompReturn Lufia2TimedStatusDigits(CpuState *cpu) {
    const uint32_t entry = 0x81e2c8u;
    ActorBridgeFrame frame = {cpu->S, cpu->host_return_valid, UINT32_MAX};
    if (!cpu->ram || cpu->DB != 0x7eu || cpu->D || cpu->_flag_D || cpu->m_flag != 1u)
        return Lufia2BridgeFallback(cpu, &frame, cpu->PB == 1u ? 0x01e2c8u : entry);
    const unsigned input = cpu->ram[0x11u] | (unsigned)cpu->ram[0x12u] << 8;
    const unsigned value = input >= 1000u ? 999u : input;
    const unsigned master = 8u * (192u + 28u * (value / 100u + (value % 100u) / 10u));
    const unsigned room = master + 40u * (master / 1324u + 2u);
    const unsigned end = cpu->Y + 9u;
    if (end > 0x10000u || !(end <= 0x11u || cpu->Y >= 0x17u) ||
        !(end <= 0xb2u || cpu->Y >= 0xb5u) || !(end <= 0x1efcu || cpu->Y >= 0x2000u) ||
        !Lufia2DecompFrameRangeAllows(0x81e808u, 0x81e835u, Lufia2DecimalDigitsHookOwned) ||
        !BattleClockAllows(cpu, entry, 0x81e308u, 2u, false, room, false, NULL))
        return Lufia2BridgeFallback(cpu, &frame, cpu->PB == 1u ? 0x01e2c8u : entry);
    if (g_snes->vPos < 225u) {
        if (g_snes->dma->hdmaPendingInit)
            return Lufia2BridgeFallback(cpu, &frame, entry);
        if (!g_snes->hdmaBeamOff)
            for (unsigned channel = 0u; channel < 8u; ++channel)
                if (g_snes->dma->channel[channel].hdmaActive)
                    return Lufia2BridgeFallback(cpu, &frame, entry);
    }
    if (frame.hrv)
        frame.host_return_pc24 = Lufia2DecompFramePairedReturnPc(cpu, entry);
    StatusDigitsClock clock;
    BeginStatusDigits(&clock, cpu, input);
    const Lufia2Memory memory = {StatusDigitsRead, StatusDigitsWrite, &clock, NULL,
                                 NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2BattleStatusDigits(&memory, &state);
    BeginFixedSpanOpcode(&clock.span);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == 0x81e307u);
    assert(clock.phase == STATUS_DIGITS_END && clock.span.index == clock.span.count &&
           !clock.span.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}

enum { BATTLE_GAUGE_CYCLE_LIMIT = 1024u };
_Static_assert(BATTLE_MULTIPLY_CYCLE_LIMIT + BATTLE_DIVIDE_CYCLE_LIMIT + 264u <=
                   BATTLE_GAUGE_CYCLE_LIMIT,
               "Gauge clock reservation");

static const FixedSpanOpcode battle_gauge_label[] = {
    {0xe2afu, 2u, 3u, 1u}, {0xe2b1u, 3u, 6u, 1u}, {0xe2b4u, 1u, 2u, 0u},
    {0xe2b5u, 3u, 6u, 1u}, {0xe2b8u, 2u, 2u, 0u}, {0xe2bau, 3u, 6u, 1u},
    {0xe2bdu, 3u, 6u, 1u}, {0xe2c0u, 1u, 2u, 0u}, {0xe2c1u, 1u, 2u, 0u},
    {0xe2c2u, 1u, 2u, 0u}, {0xe2c3u, 1u, 2u, 0u}, {0xe2c4u, 1u, 2u, 0u},
    {0xe2c5u, 1u, 2u, 0u}, {0xe2c6u, 2u, 3u, 0u}};
static const FixedSpanOpcode battle_gauge_begin[] = {
    {0xe308u, 2u, 3u, 0u}, {0xe30au, 2u, 4u, 2u}, {0xe30cu, 2u, 4u, 2u}};
static const FixedSpanOpcode battle_gauge_zero[] = {{0xe30eu, 2u, 3u, 0u}};
static const FixedSpanOpcode battle_gauge_multiply_call[] = {
    {0xe30eu, 2u, 2u, 0u}, {0xe310u, 2u, 3u, 0u}, {0xe312u, 2u, 2u, 0u},
    {0xe314u, 2u, 3u, 1u}, {0xe316u, 1u, 3u, 1u}, {0xe317u, 1u, 4u, 1u},
    {0xe318u, 4u, 8u, 3u}};
static const FixedSpanOpcode battle_gauge_divide_call[] = {
    {0xe31cu, 2u, 2u, 0u}, {0xe31eu, 1u, 3u, 1u}, {0xe31fu, 1u, 4u, 1u},
    {0xe320u, 2u, 3u, 0u}, {0xe322u, 2u, 4u, 2u}, {0xe324u, 2u, 4u, 2u},
    {0xe326u, 2u, 4u, 2u}, {0xe328u, 2u, 4u, 2u}, {0xe32au, 4u, 8u, 3u}};
static const FixedSpanOpcode battle_gauge_remainder_zero[] = {{0xe32eu, 3u, 3u, 0u},
                                                              {0xe331u, 2u, 3u, 0u}};
static const FixedSpanOpcode battle_gauge_remainder[] = {
    {0xe32eu, 3u, 3u, 0u}, {0xe331u, 2u, 2u, 0u}, {0xe333u, 2u, 4u, 2u}};
static const FixedSpanOpcode battle_gauge_round[] = {{0xe335u, 2u, 2u, 0u},
                                                     {0xe337u, 2u, 7u, 4u}};
static const FixedSpanOpcode battle_gauge_unrounded[] = {{0xe335u, 2u, 3u, 0u}};
static const FixedSpanOpcode battle_gauge_part_read[] = {{0xe339u, 2u, 3u, 0u},
                                                         {0xe33bu, 2u, 3u, 1u}};
static const FixedSpanOpcode battle_gauge_left[] = {
    {0xe345u, 1u, 2u, 0u}, {0xe346u, 2u, 3u, 1u}, {0xe348u, 3u, 6u, 1u},
    {0xe34bu, 2u, 3u, 1u}, {0xe34du, 1u, 2u, 0u}, {0xe34eu, 2u, 3u, 1u},
    {0xe350u, 2u, 3u, 1u}};
static const FixedSpanOpcode battle_gauge_middle_left[] = {
    {0xe35au, 1u, 2u, 0u}, {0xe35bu, 2u, 3u, 1u}, {0xe35du, 2u, 2u, 0u},
    {0xe35fu, 3u, 6u, 1u}, {0xe362u, 2u, 3u, 1u}, {0xe364u, 1u, 2u, 0u},
    {0xe365u, 2u, 3u, 1u}, {0xe367u, 2u, 3u, 1u}};
static const FixedSpanOpcode battle_gauge_middle_right[] = {
    {0xe371u, 1u, 2u, 0u}, {0xe372u, 2u, 3u, 1u}, {0xe374u, 2u, 2u, 0u},
    {0xe376u, 3u, 6u, 1u}, {0xe379u, 2u, 3u, 1u}, {0xe37bu, 1u, 2u, 0u},
    {0xe37cu, 2u, 3u, 1u}, {0xe37eu, 2u, 3u, 1u}};
static const FixedSpanOpcode battle_gauge_right[] = {{0xe386u, 1u, 2u, 0u},
                                                     {0xe387u, 2u, 3u, 1u},
                                                     {0xe389u, 2u, 2u, 0u},
                                                     {0xe38bu, 3u, 6u, 1u}};

typedef enum BattleGaugePhase {
    GAUGE_LABEL,
    GAUGE_BEGIN,
    GAUGE_ZERO,
    GAUGE_MULTIPLY_CALL,
    GAUGE_MULTIPLY,
    GAUGE_DIVIDE_CALL,
    GAUGE_DIVIDE,
    GAUGE_REMAINDER_ZERO,
    GAUGE_REMAINDER,
    GAUGE_ROUND,
    GAUGE_UNROUNDED,
    GAUGE_PART_READ,
    GAUGE_PART_CAP,
    GAUGE_PART_BODY
} BattleGaugePhase;

typedef struct BattleGaugeClock {
    FixedSpanClock span, multiply;
    BattleDivideClock divide;
    FixedSpanOpcode cap[4];
    Lufia2CpuState *state;
    BattleGaugePhase phase;
    unsigned part;
    uint8_t remaining;
} BattleGaugeClock;

static void SetBattleGaugePhase(BattleGaugeClock *clock, BattleGaugePhase phase) {
    const FixedSpanOpcode *timing;
    unsigned count;
    switch (phase) {
    case GAUGE_LABEL:
        timing = battle_gauge_label;
        count = 14u;
        break;
    case GAUGE_BEGIN:
        timing = battle_gauge_begin;
        count = 3u;
        break;
    case GAUGE_ZERO:
        timing = battle_gauge_zero;
        count = 1u;
        break;
    case GAUGE_MULTIPLY_CALL:
        timing = battle_gauge_multiply_call;
        count = 7u;
        break;
    case GAUGE_DIVIDE_CALL:
        timing = battle_gauge_divide_call;
        count = 9u;
        break;
    case GAUGE_REMAINDER_ZERO:
        timing = battle_gauge_remainder_zero;
        count = 2u;
        break;
    case GAUGE_REMAINDER:
        timing = battle_gauge_remainder;
        count = 3u;
        break;
    case GAUGE_ROUND:
        timing = battle_gauge_round;
        count = 2u;
        break;
    case GAUGE_UNROUNDED:
        timing = battle_gauge_unrounded;
        count = 1u;
        break;
    case GAUGE_PART_READ:
        timing = battle_gauge_part_read;
        count = 2u;
        break;
    case GAUGE_PART_CAP: {
        static const uint16_t sites[] = {0xe33du, 0xe352u, 0xe369u, 0xe380u};
        const uint16_t pc = sites[clock->part];
        const unsigned cap = clock->part == 0u || clock->part == 3u ? 5u : 8u;
        const bool capped = clock->remaining > cap;
        clock->cap[0] = (FixedSpanOpcode){pc, 2u, 2u, 0u};
        clock->cap[1] =
            (FixedSpanOpcode){(uint16_t)(pc + 2u), 2u, capped ? 2u : 3u, 0u};
        count = 2u;
        if (capped)
            clock->cap[count++] = (FixedSpanOpcode){(uint16_t)(pc + 4u), 2u, 2u, 0u};
        if (clock->part < 3u)
            clock->cap[count++] = (FixedSpanOpcode){(uint16_t)(pc + 6u), 2u, 3u, 1u};
        timing = clock->cap;
        break;
    }
    default: {
        assert(phase == GAUGE_PART_BODY && clock->part < 4u);
        static const struct {
            const FixedSpanOpcode *timing;
            unsigned count;
        } parts[] = {{battle_gauge_left, 7u},
                     {battle_gauge_middle_left, 8u},
                     {battle_gauge_middle_right, 8u},
                     {battle_gauge_right, 4u}};
        timing = parts[clock->part].timing;
        count = parts[clock->part].count;
        break;
    }
    }
    clock->phase = phase;
    clock->span.timing = timing;
    clock->span.count = count;
    clock->span.index = 0u;
}

static FixedSpanClock *PrepareBattleGaugeAccess(BattleGaugeClock *clock) {
    for (;;) {
        if (clock->phase == GAUGE_MULTIPLY) {
            BeginFixedSpanOpcode(&clock->multiply);
            if (clock->multiply.index != clock->multiply.count ||
                clock->multiply.remaining)
                return &clock->multiply;
            SetBattleGaugePhase(clock, GAUGE_DIVIDE_CALL);
        } else if (clock->phase == GAUGE_DIVIDE) {
            BeginFixedSpanOpcode(&clock->divide.span);
            if (clock->divide.phase != DIVIDE_FINISH ||
                clock->divide.span.index != clock->divide.span.count ||
                clock->divide.span.remaining) {
                PrepareBattleDivideAccess(&clock->divide);
                return &clock->divide.span;
            }
            SetBattleGaugePhase(clock, clock->state->accumulator
                                           ? GAUGE_REMAINDER
                                           : GAUGE_REMAINDER_ZERO);
        }
        BeginFixedSpanOpcode(&clock->span);
        if (clock->span.index != clock->span.count || clock->span.remaining)
            return &clock->span;
        BattleGaugePhase next;
        switch (clock->phase) {
        case GAUGE_LABEL:
            next = GAUGE_BEGIN;
            break;
        case GAUGE_BEGIN:
            next = clock->state->zero ? GAUGE_ZERO : GAUGE_MULTIPLY_CALL;
            break;
        case GAUGE_ZERO:
        case GAUGE_REMAINDER_ZERO:
        case GAUGE_ROUND:
        case GAUGE_UNROUNDED:
            next = GAUGE_PART_READ;
            break;
        case GAUGE_MULTIPLY_CALL:
            BeginBattleMultiply(&clock->multiply, clock->span.cpu, true);
            clock->phase = GAUGE_MULTIPLY;
            continue;
        case GAUGE_DIVIDE_CALL:
            BeginBattleDivide(&clock->divide, clock->span.cpu, clock->state, true);
            clock->phase = GAUGE_DIVIDE;
            continue;
        case GAUGE_REMAINDER:
            next = clock->state->zero ? GAUGE_ROUND : GAUGE_UNROUNDED;
            break;
        case GAUGE_PART_READ:
            next = GAUGE_PART_CAP;
            break;
        case GAUGE_PART_CAP:
            next = GAUGE_PART_BODY;
            break;
        default:
            assert(clock->phase == GAUGE_PART_BODY && clock->part < 3u);
            ++clock->part;
            next = GAUGE_PART_CAP;
            break;
        }
        SetBattleGaugePhase(clock, next);
    }
}

static uint8_t BattleGaugeRead(void *context, uint32_t address) {
    BattleGaugeClock *clock = context;
    FixedSpanClock *span = PrepareBattleGaugeAccess(clock);
    const uint8_t value = FixedSpanRead(span, address);
    if (clock->phase == GAUGE_PART_READ && address == 0x4eu)
        clock->remaining = value;
    return value;
}

static void BattleGaugeWrite(void *context, uint32_t address, uint8_t value) {
    BattleGaugeClock *clock = context;
    FixedSpanClock *span = PrepareBattleGaugeAccess(clock);
    FixedSpanWrite(span, address, value);
    if (clock->phase == GAUGE_PART_BODY && address == 0x4eu)
        clock->remaining = value;
}

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_GAUGE_STEPS)
#include "lufia2/battle_gauge_steps.h"

static bool GaugeOutputRangeSupported(unsigned start, unsigned end) {
    return end <= 0x10000u && (end <= 0x11u || start >= 0x17u) &&
        (end <= 0x4eu || start >= 0x54u) && (end <= 0x1ef8u || start >= 0x2000u);
}

void Lufia2GaugeStepHook(CpuState *cpu, uint32_t entry) {
    if (!Lufia2GaugeStepHookOwned(entry, Lufia2GaugeStepHook) || cpu != &g_cpu ||
        cpu->PB != 0x81u || cpu->D || cpu->_flag_D || cpu->x_flag ||
        !Lufia2DecompOpcodeWindowReady() || !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles)
        return;
    FixedSpanOpcode timing[LUFIA2_GAUGE_PART_MAX_OPCODES];
    unsigned count, reserve, part = 0u;
    uint32_t end;
    switch (entry) {
    case 0x81e308u:
        for (unsigned i = 0u; i < 3u; ++i)
            timing[i] = battle_gauge_begin[i];
        timing[3] = (FixedSpanOpcode){0xe30eu, 2u, 2u, 0u};
        count = LUFIA2_GAUGE_BEGIN_OPCODES;
        reserve = 160u;
        end = 0x81e310u;
        break;
    case 0x81e339u:
        for (unsigned i = 0u; i < LUFIA2_GAUGE_READ_OPCODES; ++i)
            timing[i] = battle_gauge_part_read[i];
        count = LUFIA2_GAUGE_READ_OPCODES;
        reserve = 96u;
        end = 0x81e33du;
        break;
    case 0x81e310u:
        for (unsigned i = 0u; i < LUFIA2_GAUGE_SCALE_OPCODES; ++i)
            timing[i] = battle_gauge_multiply_call[i + 1u];
        count = LUFIA2_GAUGE_SCALE_OPCODES;
        reserve = 160u;
        end = 0x81e318u;
        break;
    default: {
        static const uint32_t entries[] = {0x81e33du, 0x81e352u, 0x81e369u, 0x81e380u};
        static const uint32_t ends[] = {0x81e352u, 0x81e369u, 0x81e380u, 0x81e38eu};
        static const unsigned reserves[] = {288u, 304u, 304u, 192u};
        while (entries[part] != entry)
            ++part;
        const unsigned start = cpu->Y + 10u + part * 2u;
        if (cpu->m_flag != 1u || cpu->DB != 0x7eu ||
            !GaugeOutputRangeSupported(start, start + 1u))
            return;
        BattleGaugeClock plan;
        plan.part = part;
        plan.remaining = (uint8_t)cpu->A;
        SetBattleGaugePhase(&plan, GAUGE_PART_CAP);
        count = plan.span.count;
        for (unsigned i = 0u; i < count; ++i)
            timing[i] = plan.span.timing[i];
        SetBattleGaugePhase(&plan, GAUGE_PART_BODY);
        assert(count + plan.span.count <= LUFIA2_GAUGE_PART_MAX_OPCODES);
        for (unsigned i = 0u; i < plan.span.count; ++i)
            timing[count++] = plan.span.timing[i];
        reserve = reserves[part];
        end = ends[part];
        break;
    }
    }
    if (cpu->master_cycles > UINT64_MAX - reserve ||
        !Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve, 0x1fffu, true, false) ||
        !Lufia2DecompFrameRangeAllows(entry, end, Lufia2GaugeStepHookOwned) ||
        Lufia2DecompFrameSpanBudget(entry, end, Lufia2GaugeStepHook) < count)
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return;
    Lufia2DecompRomOpcodeSpan fetch;
    const bool prepared = Lufia2DecompPrepareRomOpcodeSpan(cpu, entry, end - entry, &fetch);
    FixedSpanClock clock = {.cpu = cpu, .bank = 0x810000u, .timing = timing,
        .count = count, .opcode_span = prepared ? &fetch : NULL};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const uint64_t start = cpu->master_cycles;
    const Lufia2ExecutionResult result = entry == 0x81e310u
        ? Lufia2BattlePrepareGaugeScaleStep(&memory, &state)
        : (entry == 0x81e308u || entry == 0x81e339u)
            ? Lufia2BattleBeginGaugeStep(&memory, &state, entry)
            : Lufia2BattleGaugePartStep(&memory, &state, entry);
    if (entry == 0x81e308u)
        timing[3].cycles = result.pc == 0x81e339u ? 3u : 2u;
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY);
    assert(clock.index == clock.count && !clock.remaining);
    assert(cpu->master_cycles - start <= reserve);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}

#endif

RecompReturn Lufia2TimedBattleGauge(CpuState *cpu, bool label) {
    const uint32_t entry = label ? 0x81e2afu : 0x81e308u;
    ActorBridgeFrame frame = {cpu->S, cpu->host_return_valid, UINT32_MAX};
    const unsigned master = BATTLE_GAUGE_CYCLE_LIMIT * 8u;
    const unsigned room = master + 40u * (master / 1324u + 2u);
    const unsigned start = cpu->Y + (label ? 0u : 10u),
                   end = cpu->Y + (label ? 11u : 17u);
    if (!cpu->ram || cpu->DB != 0x7eu || cpu->D || cpu->_flag_D || cpu->m_flag != 1u ||
        (label && cpu->Y < 6u) ||
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_GAUGE_STEPS)
        !GaugeOutputRangeSupported(start, end) ||
#else
        end > 0x10000u || !(end <= 0x11u || start >= 0x17u) ||
        !(end <= 0x4eu || start >= 0x54u) || !(end <= 0x1ef8u || start >= 0x2000u) ||
#endif
        !Lufia2DecompFrameRangeAllows(0x80834cu, 0x808378u, Lufia2BattleMultiplyHookOwned) ||
#if defined(LUFIA2_HAVE_NATIVE_DIVIDE_BIT_SPANS)
        !Lufia2DecompFrameRangeAllows(0x808378u, 0x808450u, Lufia2DivideBitHookOwned) ||
#else
        !Lufia2DecompFrameRangeQuiet(0x808378u, 0x808450u) ||
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_GAUGE_STEPS)
        !BattleQuietClockAllows(cpu, entry, 0x81e38fu, 2u, false, room, Lufia2GaugeStepHookOwned))
#else
        !BattleQuietClockSupported(cpu, entry, 0x81e38fu, 2u, false, room))
#endif
        return Lufia2BridgeFallback(cpu, &frame,
                                   cpu->PB == 1u ? entry & 0x7fffffu : entry);
    if (frame.hrv)
        frame.host_return_pc24 = Lufia2DecompFramePairedReturnPc(cpu, entry);
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    BattleGaugeClock clock = {0};
    clock.span.cpu = cpu;
    clock.span.bank = 0x810000u;
    clock.state = &state;
    SetBattleGaugePhase(&clock, label ? GAUGE_LABEL : GAUGE_BEGIN);
    const Lufia2Memory memory = {BattleGaugeRead, BattleGaugeWrite, &clock, NULL, NULL};
    const Lufia2ExecutionResult result =
        label ? Lufia2BattleStatusGauge(&memory, &state)
              : Lufia2BattleFillStatusGauge(&memory, &state);
    BeginFixedSpanOpcode(&clock.span);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == 0x81e38eu);
    assert(clock.phase == GAUGE_PART_BODY && clock.part == 3u &&
           clock.span.index == clock.span.count && !clock.span.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}

enum { BATTLE_STATUS_CYCLE_LIMIT = 5600u };
_Static_assert(700u + 344u + 2u * 696u + 3u * BATTLE_GAUGE_CYCLE_LIMIT <=
                   BATTLE_STATUS_CYCLE_LIMIT,
               "Status detail clock reservation");

static const FixedSpanOpcode status_detail_begin[] = {
    {0xe1b5u, 1u, 3u, 1u}, {0xe1b6u, 1u, 4u, 2u}, {0xe1b7u, 2u, 3u, 0u},
    {0xe1b9u, 4u, 6u, 2u}, {0xe1bdu, 1u, 4u, 2u}, {0xe1beu, 2u, 3u, 0u},
    {0xe1c0u, 3u, 5u, 2u}, {0xe1c3u, 1u, 2u, 0u}, {0xe1c4u, 1u, 5u, 2u},
    {0xe1c5u, 1u, 4u, 2u}, {0xe1c6u, 1u, 4u, 2u}, {0xe1c7u, 2u, 2u, 0u},
    {0xe1c9u, 1u, 3u, 1u}, {0xe1cau, 1u, 4u, 1u}, {0xe1cbu, 2u, 3u, 0u},
    {0xe1cdu, 2u, 5u, 2u}, {0xe1cfu, 1u, 2u, 0u}, {0xe1d0u, 3u, 5u, 2u},
    {0xe1d3u, 1u, 2u, 0u}, {0xe1d4u, 2u, 3u, 0u}, {0xe1d6u, 2u, 2u, 0u},
    {0xe1d8u, 2u, 3u, 1u},
};

static const FixedSpanOpcode status_detail_symbols[] = {
    {0xe1dau, 1u, 2u, 0u}, {0xe1dbu, 3u, 6u, 1u}, {0xe1deu, 2u, 2u, 0u},
    {0xe1e0u, 3u, 6u, 1u}, {0xe1e3u, 1u, 2u, 0u}, {0xe1e4u, 1u, 2u, 0u},
    {0xe1e5u, 1u, 2u, 0u}, {0xe1e6u, 2u, 5u, 2u}, {0xe1e8u, 2u, 3u, 0u},
};

static const FixedSpanOpcode status_detail_symbols_last[] = {
    {0xe1dau, 1u, 2u, 0u}, {0xe1dbu, 3u, 6u, 1u}, {0xe1deu, 2u, 2u, 0u},
    {0xe1e0u, 3u, 6u, 1u}, {0xe1e3u, 1u, 2u, 0u}, {0xe1e4u, 1u, 2u, 0u},
    {0xe1e5u, 1u, 2u, 0u}, {0xe1e6u, 2u, 5u, 2u}, {0xe1e8u, 2u, 2u, 0u},
};

static const FixedSpanOpcode status_detail_level_call[] = {
    {0xe1eau, 1u, 5u, 2u}, {0xe1ebu, 1u, 5u, 2u}, {0xe1ecu, 3u, 5u, 1u},
    {0xe1efu, 1u, 4u, 2u}, {0xe1f0u, 2u, 3u, 0u}, {0xe1f2u, 3u, 3u, 0u},
    {0xe1f5u, 1u, 2u, 0u}, {0xe1f6u, 2u, 3u, 0u}, {0xe1f8u, 3u, 6u, 2u},
};

static const FixedSpanOpcode status_detail_level_prefix[] = {
    {0xe1fbu, 2u, 2u, 0u}, {0xe1fdu, 3u, 6u, 1u}, {0xe200u, 1u, 2u, 0u},
    {0xe201u, 3u, 6u, 1u}, {0xe204u, 2u, 3u, 1u},
};

static const FixedSpanOpcode status_detail_level_single[] = {
    {0xe206u, 2u, 3u, 0u},
};

static const FixedSpanOpcode status_detail_level_double[] = {
    {0xe206u, 2u, 2u, 0u},
    {0xe208u, 1u, 2u, 0u},
    {0xe209u, 2u, 2u, 0u},
    {0xe20bu, 3u, 6u, 1u},
};

static const FixedSpanOpcode status_detail_level_end[] = {
    {0xe20eu, 2u, 3u, 1u}, {0xe210u, 1u, 2u, 0u}, {0xe211u, 2u, 2u, 0u},
    {0xe213u, 3u, 6u, 1u}, {0xe216u, 1u, 5u, 2u}, {0xe217u, 2u, 3u, 0u},
    {0xe219u, 1u, 2u, 0u}, {0xe21au, 1u, 2u, 0u}, {0xe21bu, 3u, 3u, 0u},
    {0xe21eu, 1u, 2u, 0u}, {0xe21fu, 3u, 6u, 2u}, {0xe222u, 2u, 4u, 2u},
    {0xe224u, 3u, 6u, 2u}, {0xe227u, 2u, 4u, 2u}, {0xe229u, 2u, 3u, 0u},
    {0xe22bu, 2u, 2u, 0u}, {0xe22du, 2u, 3u, 1u}, {0xe22fu, 2u, 2u, 0u},
    {0xe231u, 2u, 3u, 1u}, {0xe233u, 1u, 4u, 2u}, {0xe234u, 1u, 4u, 2u},
    {0xe235u, 3u, 6u, 2u},
};

static const FixedSpanOpcode status_detail_hp_gauge[] = {
    {0xe238u, 3u, 6u, 2u},
};

static const FixedSpanOpcode status_detail_mp_digits[] = {
    {0xe23bu, 1u, 5u, 2u}, {0xe23cu, 1u, 5u, 2u}, {0xe23du, 2u, 3u, 0u},
    {0xe23fu, 1u, 2u, 0u}, {0xe240u, 1u, 2u, 0u}, {0xe241u, 3u, 3u, 0u},
    {0xe244u, 1u, 2u, 0u}, {0xe245u, 3u, 6u, 2u}, {0xe248u, 2u, 4u, 2u},
    {0xe24au, 3u, 6u, 2u}, {0xe24du, 2u, 4u, 2u}, {0xe24fu, 2u, 3u, 0u},
    {0xe251u, 2u, 2u, 0u}, {0xe253u, 2u, 3u, 1u}, {0xe255u, 2u, 2u, 0u},
    {0xe257u, 2u, 3u, 1u}, {0xe259u, 1u, 4u, 2u}, {0xe25au, 1u, 4u, 2u},
    {0xe25bu, 3u, 6u, 2u},
};

static const FixedSpanOpcode status_detail_mp_gauge[] = {
    {0xe25eu, 3u, 6u, 2u},
};

static const FixedSpanOpcode status_detail_ip_gauge[] = {
    {0xe261u, 1u, 5u, 2u}, {0xe262u, 1u, 5u, 2u}, {0xe263u, 2u, 3u, 0u},
    {0xe265u, 1u, 2u, 0u}, {0xe266u, 1u, 2u, 0u}, {0xe267u, 3u, 3u, 0u},
    {0xe26au, 1u, 2u, 0u}, {0xe26bu, 2u, 3u, 0u}, {0xe26du, 2u, 2u, 0u},
    {0xe26fu, 3u, 6u, 1u}, {0xe272u, 1u, 2u, 0u}, {0xe273u, 3u, 6u, 1u},
    {0xe276u, 2u, 2u, 0u}, {0xe278u, 3u, 6u, 1u}, {0xe27bu, 1u, 2u, 0u},
    {0xe27cu, 3u, 6u, 1u}, {0xe27fu, 3u, 5u, 1u}, {0xe282u, 2u, 3u, 1u},
    {0xe284u, 2u, 3u, 1u}, {0xe286u, 2u, 2u, 0u}, {0xe288u, 2u, 3u, 1u},
    {0xe28au, 2u, 3u, 1u}, {0xe28cu, 2u, 2u, 0u}, {0xe28eu, 2u, 3u, 1u},
    {0xe290u, 2u, 3u, 0u}, {0xe292u, 2u, 5u, 2u}, {0xe294u, 1u, 2u, 0u},
    {0xe295u, 4u, 6u, 2u}, {0xe299u, 1u, 2u, 0u}, {0xe29au, 2u, 3u, 0u},
    {0xe29cu, 1u, 2u, 0u}, {0xe29du, 4u, 5u, 1u}, {0xe2a1u, 1u, 2u, 0u},
    {0xe2a2u, 4u, 5u, 1u}, {0xe2a6u, 3u, 6u, 1u}, {0xe2a9u, 3u, 6u, 2u},
};

static const FixedSpanOpcode status_detail_end[] = {
    {0xe2acu, 1u, 5u, 2u},
    {0xe2adu, 1u, 4u, 1u},
};

bool Lufia2BattleStatusStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_STATUS_STEPS)
    return (pc == 0x81e1b5u || pc == 0x81e1dau || pc == 0x81e1eau || pc == 0x81e1fbu ||
        pc == 0x81e23bu || pc == 0x81e261u || pc == 0x81e290u || pc == 0x81e2acu) &&
        hook == Lufia2BattleStatusStepHook;
#else
    (void)pc;
    (void)hook;
    return false;
#endif
}

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_STATUS_STEPS)
#include "lufia2/battle_status_steps.h"

_Static_assert(LUFIA2_BATTLE_STATUS_MAX_SYMBOLS * 9u <=
                   LUFIA2_BATTLE_STATUS_MAX_OPCODES,
               "Status symbol clock bound");
_Static_assert(LUFIA2_BATTLE_STATUS_MAX_OPCODES <= 32u, "Status progress mask");

static unsigned StatusStackWord(const CpuState *cpu, unsigned offset) {
    return cpu->ram[cpu->S + offset] | (unsigned)cpu->ram[cpu->S + offset + 1u] << 8;
}

static bool StatusStepInputsFit(const CpuState *cpu, uint32_t entry) {
    if (entry == 0x81e1b5u)
        return cpu->X <= 6u && !(cpu->X & 1u) &&
               (cpu->DB == 0x7eu || cpu->DB == 0x7fu || (cpu->DB & 0x7fu) < 0x40u);
    if (cpu->DB != 0x7eu)
        return false;
    if (entry == 0x81e290u) {
        const unsigned slot = StatusStackWord(cpu, 1u);
        return slot <= 6u && !(slot & 1u) && cpu->Y >= 0x2000u && cpu->Y <= 0xfffbu;
    }
    if (entry == 0x81e1eau || entry == 0x81e1fbu || entry == 0x81e23bu ||
        entry == 0x81e261u) {
        const unsigned record = StatusStackWord(cpu, entry == 0x81e1fbu ? 1u : 3u);
        if (record < 0x200u || record > 0xff43u)
            return false;
    }
    if (entry == 0x81e1fbu)
        return cpu->Y >= 0x2000u && cpu->Y <= 0xffefu;
    if (entry == 0x81e261u) {
        const unsigned cursor = (StatusStackWord(cpu, 1u) + 0x40u) & 0xffffu;
        return cursor >= 0x2000u && cursor <= 0xfff7u;
    }
    return true;
}

static void AppendStatusStepTiming(FixedSpanOpcode *timing, unsigned *count,
                                   const FixedSpanOpcode *source, unsigned size) {
    memcpy(timing + *count, source, size * sizeof timing[0]);
    *count += size;
}

static unsigned PrepareStatusStepClock(const CpuState *cpu, uint32_t entry,
                                       FixedSpanOpcode *timing, unsigned symbols) {
    unsigned count = 0u;
    switch (entry) {
    case 0x81e1b5u:
        AppendStatusStepTiming(timing, &count, status_detail_begin, 22u);
        break;
    case 0x81e1dau: {
        const unsigned remaining = cpu->ram[0x1bu] ? cpu->ram[0x1bu] : 256u;
        for (unsigned i = 0u; i < symbols; ++i)
            AppendStatusStepTiming(timing, &count,
                                   i + 1u == remaining ? status_detail_symbols_last
                                                       : status_detail_symbols,
                                   9u);
        break;
    }
    case 0x81e1eau:
        AppendStatusStepTiming(timing, &count, status_detail_level_call, 8u);
        break;
    case 0x81e1fbu:
        AppendStatusStepTiming(timing, &count, status_detail_level_prefix, 5u);
        AppendStatusStepTiming(timing, &count,
                               cpu->ram[0xb3u] ? status_detail_level_double
                                               : status_detail_level_single,
                               cpu->ram[0xb3u] ? 4u : 1u);
        AppendStatusStepTiming(timing, &count, status_detail_level_end, 21u);
        break;
    case 0x81e23bu:
        AppendStatusStepTiming(timing, &count, status_detail_mp_digits, 18u);
        break;
    case 0x81e261u:
        AppendStatusStepTiming(timing, &count, status_detail_ip_gauge, 24u);
        break;
    case 0x81e290u:
        AppendStatusStepTiming(timing, &count, status_detail_ip_gauge + 24u, 11u);
        break;
    default:
        AppendStatusStepTiming(timing, &count, status_detail_end, 2u);
        break;
    }
    return count;
}

void Lufia2BattleStatusStepHook(CpuState *cpu, uint32_t entry) {
    if (!Lufia2BattleStatusStepHookOwned(entry, Lufia2BattleStatusStepHook) ||
        cpu != &g_cpu || cpu->PB != 0x81u || cpu->D || cpu->_flag_D ||
        cpu->m_flag != 1u || cpu->x_flag || !cpu->ram || cpu->S < 0x1f00u ||
        cpu->S > 0x1ff0u || !Lufia2DecompFrameReturnCpuReady() ||
        cpu->coprocessor_master_cycles != cpu->master_cycles ||
        !StatusStepInputsFit(cpu, entry))
        return;
    const bool symbols = entry == 0x81e1dau;
    uint32_t fence;
    unsigned count, reserve;
    switch (entry) {
    case 0x81e1b5u:
        fence = 0x81e1dau;
        count = 22u;
        reserve = 672u;
        break;
    case 0x81e1dau:
        fence = 0x81e1eau;
        count = 9u;
        reserve = 296u;
        break;
    case 0x81e1eau:
        fence = 0x81e1f8u;
        count = 8u;
        reserve = 288u;
        break;
    case 0x81e1fbu:
        fence = 0x81e235u;
        count = cpu->ram[0xb3u] ? 30u : 27u;
        reserve = 864u;
        break;
    case 0x81e23bu:
        fence = 0x81e25bu;
        count = 18u;
        reserve = 576u;
        break;
    case 0x81e261u:
        fence = 0x81e290u;
        count = 24u;
        reserve = 704u;
        break;
    case 0x81e290u:
        fence = 0x81e2a9u;
        count = 11u;
        reserve = 416u;
        break;
    default:
        fence = 0x81e2aeu;
        count = 2u;
        reserve = 128u;
        break;
    }
    if (!Lufia2DecompFrameRangeAllows(entry, fence, Lufia2BattleStatusStepHookOwned))
        return;
    const unsigned budget =
        Lufia2DecompFrameSpanBudget(entry, fence, Lufia2BattleStatusStepHook);
    unsigned steps = 1u;
    if (symbols) {
        const unsigned remaining = cpu->ram[0x1bu] ? cpu->ram[0x1bu] : 256u;
        steps = remaining < LUFIA2_BATTLE_STATUS_MAX_SYMBOLS
                    ? remaining
                    : LUFIA2_BATTLE_STATUS_MAX_SYMBOLS;
        if (steps > budget / 9u)
            steps = budget / 9u;
        for (; steps; --steps) {
            reserve = steps * 256u + 40u;
            if (cpu->Y >= 0x2000u && cpu->Y <= 0xffffu - 2u * steps &&
                cpu->master_cycles <= UINT64_MAX - reserve &&
                Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve, 0x1ff0u, false, false))
                break;
        }
        count = steps * 9u;
    }
    if (!steps || budget < count || cpu->master_cycles > UINT64_MAX - reserve ||
        (!symbols && !Lufia2BridgeOpcodeWindowSupported(cpu, entry, reserve, 0x1ff0u, false, false)))
        return;
    uint64_t phase, charged;
    snes_refresh_state_get(&phase, &charged);
    if (phase >= 1364u || (charged && charged != cpu->master_cycles))
        return;
    FixedSpanOpcode timing[LUFIA2_BATTLE_STATUS_MAX_OPCODES];
    const unsigned prepared_count = PrepareStatusStepClock(cpu, entry, timing, steps);
    assert(prepared_count == count);
    (void)prepared_count;
    Lufia2DecompRomOpcodeSpan fetch;
    const unsigned bytes = (unsigned)(fence - entry);
    const bool prepared =
        Lufia2DecompPrepareRomOpcodeSpan(cpu, entry, bytes < 32u ? bytes : 32u, &fetch);
    FixedSpanClock clock = {.cpu = cpu,
                            .bank = 0x810000u,
                            .timing = timing,
                            .count = count,
                            .opcode_span = prepared ? &fetch : NULL};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const uint64_t start = cpu->master_cycles;
    const Lufia2ExecutionResult result =
        Lufia2BattleStatusStep(&memory, &state, entry, steps);
    BeginFixedSpanOpcode(&clock);
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY &&
           result.pc == (symbols && !state.zero ? entry : fence));
    assert(clock.index == count && !clock.remaining);
    assert(cpu->master_cycles - start <= reserve);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(count, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}

#endif

typedef struct StatusDetailClock {
    FixedSpanClock span;
    unsigned symbols_left;
    unsigned child;
    bool level_has_tens;
} StatusDetailClock;

static void SetStatusDetailPlan(StatusDetailClock *clock, const FixedSpanOpcode *timing,
                                unsigned count) {
    clock->span.timing = timing;
    clock->span.count = count;
    clock->span.index = 0u;
    clock->span.remaining = 0u;
}

#define STATUS_DETAIL_PLAN(clock, name)                                                \
    SetStatusDetailPlan(clock, status_detail_##name,                                   \
                        sizeof status_detail_##name / sizeof *status_detail_##name)

static FixedSpanClock *PrepareStatusDetailAccess(StatusDetailClock *clock) {
    BeginFixedSpanOpcode(&clock->span);
    while (clock->span.index == clock->span.count && !clock->span.remaining) {
        if (clock->span.timing == status_detail_begin) {
            clock->symbols_left = 5u;
            STATUS_DETAIL_PLAN(clock, symbols);
        } else if (clock->span.timing == status_detail_symbols ||
                   clock->span.timing == status_detail_symbols_last) {
            if (--clock->symbols_left == 0u)
                STATUS_DETAIL_PLAN(clock, level_call);
            else if (clock->symbols_left == 1u)
                STATUS_DETAIL_PLAN(clock, symbols_last);
            else
                STATUS_DETAIL_PLAN(clock, symbols);
        } else if (clock->span.timing == status_detail_level_prefix) {
            if (clock->level_has_tens)
                STATUS_DETAIL_PLAN(clock, level_double);
            else
                STATUS_DETAIL_PLAN(clock, level_single);
        } else if (clock->span.timing == status_detail_level_single ||
                   clock->span.timing == status_detail_level_double) {
            STATUS_DETAIL_PLAN(clock, level_end);
        } else {
            assert(false);
            break;
        }
        BeginFixedSpanOpcode(&clock->span);
    }
    return &clock->span;
}

static uint8_t StatusDetailRead(void *context, uint32_t address) {
    return FixedSpanRead(PrepareStatusDetailAccess(context), address);
}

static void StatusDetailWrite(void *context, uint32_t address, uint8_t value) {
    FixedSpanWrite(PrepareStatusDetailAccess(context), address, value);
}

static void FinishStatusChild(FixedSpanClock *span, Lufia2CpuState *state,
                              uint16_t return_site) {
    const FixedSpanOpcode rts = {return_site, 1u, 6u, 2u};
    *span = (FixedSpanClock){
        .cpu = span->cpu, .bank = 0x810000u, .timing = &rts, .count = 1u};
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, span, NULL, NULL};
    (void)memory.read_byte(memory.context, ++state->stack);
    (void)memory.read_byte(memory.context, ++state->stack);
    BeginFixedSpanOpcode(span);
    assert(span->index == span->count && !span->remaining);
}

static uint8_t StatusDetailChild(void *context, Lufia2CpuState *state, uint32_t target,
                                 uint32_t site, uint8_t frame) {
    StatusDetailClock *clock = context;
    static const uint16_t sites[] = {0xe1f8u, 0xe235u, 0xe238u,
                                     0xe25bu, 0xe25eu, 0xe2a9u};
    BeginFixedSpanOpcode(&clock->span);
    assert(frame == 2u && clock->child < 6u &&
           site == (0x810000u | sites[clock->child]));
    assert(clock->span.index == clock->span.count && !clock->span.remaining);
    Lufia2ExecutionResult result;
    if (target == 0x81e808u) {
        BattleDigitsClock digits;
        BeginBattleDigits(&digits, clock->span.cpu, state->x / 100u,
                          (state->x % 100u) / 10u, true);
        const Lufia2Memory memory = {BattleDigitsRead, BattleDigitsWrite, &digits, NULL,
                                     NULL};
        result = Lufia2DecimalDigits3(&memory, state);
        (void)memory.read_byte(memory.context, ++state->stack);
        (void)memory.read_byte(memory.context, ++state->stack);
        BeginFixedSpanOpcode(&digits.span);
        assert(digits.phase == DIGITS_FINISH &&
               digits.span.index == digits.span.count && !digits.span.remaining);
    } else if (target == 0x81e2c8u) {
        const unsigned value =
            clock->span.cpu->ram[0x11u] | (unsigned)clock->span.cpu->ram[0x12u] << 8;
        StatusDigitsClock digits;
        BeginStatusDigits(&digits, clock->span.cpu, value);
        const Lufia2Memory memory = {StatusDigitsRead, StatusDigitsWrite, &digits, NULL,
                                     NULL};
        result = Lufia2BattleStatusDigits(&memory, state);
        BeginFixedSpanOpcode(&digits.span);
        assert(digits.phase == STATUS_DIGITS_END &&
               digits.span.index == digits.span.count && !digits.span.remaining);
        FinishStatusChild(&digits.span, state, 0xe307u);
    } else {
        assert(target == 0x81e308u);
        BattleGaugeClock gauge = {0};
        gauge.span.cpu = clock->span.cpu;
        gauge.span.bank = 0x810000u;
        gauge.state = state;
        SetBattleGaugePhase(&gauge, GAUGE_BEGIN);
        const Lufia2Memory memory = {BattleGaugeRead, BattleGaugeWrite, &gauge, NULL,
                                     NULL};
        result = Lufia2BattleFillStatusGauge(&memory, state);
        BeginFixedSpanOpcode(&gauge.span);
        assert(gauge.phase == GAUGE_PART_BODY && gauge.part == 3u &&
               gauge.span.index == gauge.span.count && !gauge.span.remaining);
        FinishStatusChild(&gauge.span, state, 0xe38eu);
    }
    assert(result.flow == LUFIA2_EXECUTION_RETURNED);
    switch (clock->child++) {
    case 0u:
        STATUS_DETAIL_PLAN(clock, level_prefix);
        break;
    case 1u:
        STATUS_DETAIL_PLAN(clock, hp_gauge);
        break;
    case 2u:
        STATUS_DETAIL_PLAN(clock, mp_digits);
        break;
    case 3u:
        STATUS_DETAIL_PLAN(clock, mp_gauge);
        break;
    case 4u:
        STATUS_DETAIL_PLAN(clock, ip_gauge);
        break;
    default:
        STATUS_DETAIL_PLAN(clock, end);
        break;
    }
    return 1u;
}

static bool BattleStatusRecordSupported(const CpuState *cpu, unsigned slot,
                                        unsigned *record) {
    if (slot > 6u || (slot & 1u))
        return false;
    const unsigned pointer = 0xa64u + slot;
    *record = cpu->ram[pointer] | (unsigned)cpu->ram[pointer + 1u] << 8;
    return *record >= 0x200u && *record <= 0xff43u &&
           (*record + 0xbdu <= 0x1ee0u || *record >= 0x2000u) &&
           (*record + 0xbdu <= 0x2c00u || *record >= 0x2f00u);
}

static void BeginStatusDetail(StatusDetailClock *clock, CpuState *cpu,
                              unsigned record) {
    *clock = (StatusDetailClock){0};
    clock->span.cpu = cpu;
    clock->span.bank = 0x810000u;
    clock->level_has_tens = cpu->ram[record + 0xeu] % 100u >= 10u;
    STATUS_DETAIL_PLAN(clock, begin);
}

RecompReturn Lufia2TimedStatusDetail(CpuState *cpu) {
    const uint32_t entry = 0x81e1b5u;
    ActorBridgeFrame frame = {cpu->S, cpu->host_return_valid, UINT32_MAX};
    const unsigned master = 8u * BATTLE_STATUS_CYCLE_LIMIT;
    const unsigned room = master + 40u * (master / 1324u + 2u);
    if (!cpu->ram || cpu->DB != 0x7eu || cpu->D || cpu->_flag_D || cpu->m_flag != 1u ||
        cpu->X > 6u || (cpu->X & 1u) ||
        !BattleQuietClockAllows(cpu, entry, 0x81e2afu, 2u, false, room, Lufia2BattleStatusStepHookOwned) ||
        !Lufia2DecompFrameRangeQuiet(0x81e2afu, 0x81e38fu) ||
        !Lufia2DecompFrameRangeAllows(0x81e808u, 0x81e835u, Lufia2DecimalDigitsHookOwned) ||
        !Lufia2DecompFrameRangeAllows(0x80834cu, 0x808378u, Lufia2BattleMultiplyHookOwned) ||
        !Lufia2DecompFrameRangeQuiet(0x808378u, 0x808450u))
        return Lufia2BridgeFallback(cpu, &frame, cpu->PB == 1u ? 0x01e1b5u : entry);
    unsigned record;
    if (!BattleStatusRecordSupported(cpu, cpu->X, &record))
        return Lufia2BridgeFallback(cpu, &frame, entry);
    if (frame.hrv)
        frame.host_return_pc24 = Lufia2DecompFramePairedReturnPc(cpu, entry);
    StatusDetailClock clock;
    BeginStatusDetail(&clock, cpu, record);
    const Lufia2Memory memory = {StatusDetailRead, StatusDetailWrite, &clock, NULL,
                                 NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result =
        Lufia2BattleDrawPartyStatusDetail(&memory, &state, StatusDetailChild, &clock);
    BeginFixedSpanOpcode(&clock.span);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == 0x81e2aeu);
    assert(clock.child == 6u && clock.span.index == clock.span.count &&
           !clock.span.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}

#undef STATUS_DETAIL_PLAN

static const FixedSpanOpcode staged_command_begin[] = {
    {0xd081u, 2u, 3u, 0u}, {0xd083u, 1u, 2u, 0u}, {0xd084u, 3u, 5u, 2u},
    {0xd087u, 1u, 2u, 0u}, {0xd088u, 4u, 6u, 2u}, {0xd08cu, 1u, 2u, 0u},
};

static const FixedSpanOpcode staged_command_begin_end[] = {
    {0xd090u, 1u, 2u, 0u},
    {0xd091u, 2u, 3u, 0u},
    {0xd093u, 3u, 6u, 2u},
};

static const FixedSpanOpcode staged_command_cancel[] = {
    {0xd096u, 2u, 2u, 0u},
    {0xd098u, 3u, 3u, 0u},
};

static const FixedSpanOpcode staged_command_status[] = {
    {0xd096u, 2u, 3u, 0u}, {0xd09bu, 2u, 3u, 0u}, {0xd09du, 4u, 6u, 2u},
    {0xd0a1u, 1u, 2u, 0u}, {0xd0a2u, 1u, 2u, 0u}, {0xd0a3u, 2u, 3u, 0u},
    {0xd0a5u, 3u, 6u, 2u},
};

static const FixedSpanOpcode staged_command_window[] = {
    {0xd0a8u, 2u, 3u, 0u}, {0xd0aau, 4u, 6u, 2u}, {0xd0aeu, 1u, 2u, 0u},
    {0xd0afu, 2u, 3u, 0u}, {0xd0b1u, 2u, 2u, 0u}, {0xd0b3u, 3u, 4u, 1u},
    {0xd0b6u, 2u, 2u, 0u}, {0xd0b8u, 3u, 4u, 1u}, {0xd0bbu, 3u, 3u, 0u},
    {0xd0beu, 3u, 5u, 2u}, {0xd0c1u, 3u, 6u, 2u},
};

static const FixedSpanOpcode staged_command_end[] = {
    {0xd0c4u, 1u, 2u, 0u},
};

typedef struct StagedCommandClock {
    FixedSpanClock span;
    FixedSpanOpcode party_read;
    unsigned child;
    unsigned record;
} StagedCommandClock;

static void SetStagedCommandPlan(StagedCommandClock *clock,
                                 const FixedSpanOpcode *timing, unsigned count) {
    clock->span.timing = timing;
    clock->span.count = count;
    clock->span.index = 0u;
    clock->span.remaining = 0u;
}

#define STAGED_COMMAND_PLAN(clock, name)                                               \
    SetStagedCommandPlan(clock, staged_command_##name,                                 \
                         sizeof staged_command_##name / sizeof *staged_command_##name)

static FixedSpanClock *PrepareStagedCommandAccess(StagedCommandClock *clock,
                                                  uint32_t address) {
    BeginFixedSpanOpcode(&clock->span);
    if (clock->span.index == clock->span.count && !clock->span.remaining) {
        if (clock->span.timing == staged_command_begin) {
            clock->party_read = (FixedSpanOpcode){
                0xd08du, 3u, (uint8_t)(5u + ((address >> 8) != 0x7e15u)), 2u};
            SetStagedCommandPlan(clock, &clock->party_read, 1u);
        } else {
            assert(clock->span.timing == &clock->party_read);
            STAGED_COMMAND_PLAN(clock, begin_end);
        }
    }
    return &clock->span;
}

static uint8_t StagedCommandRead(void *context, uint32_t address) {
    return FixedSpanRead(PrepareStagedCommandAccess(context, address), address);
}

static void StagedCommandWrite(void *context, uint32_t address, uint8_t value) {
    FixedSpanWrite(PrepareStagedCommandAccess(context, address), address, value);
}

static uint8_t StagedCommandChild(void *context, Lufia2CpuState *state, uint32_t target,
                                  uint32_t site, uint8_t frame) {
    StagedCommandClock *clock = context;
    BeginFixedSpanOpcode(&clock->span);
    assert(frame == 2u && clock->span.index == clock->span.count &&
           !clock->span.remaining);
    if (clock->child == 0u) {
        assert(site == 0x81d093u && target == 0x81d12eu);
        FinishStatusChild(&clock->span, state, 0xd12eu);
        if (state->carry)
            STAGED_COMMAND_PLAN(clock, cancel);
        else
            STAGED_COMMAND_PLAN(clock, status);
    } else if (clock->child == 1u) {
        assert(site == 0x81d0a5u && target == 0x81e1b5u);
        StatusDetailClock status;
        BeginStatusDetail(&status, clock->span.cpu, clock->record);
        const Lufia2Memory memory = {StatusDetailRead, StatusDetailWrite, &status, NULL,
                                     NULL};
        const Lufia2ExecutionResult result = Lufia2BattleDrawPartyStatusDetail(
            &memory, state, StatusDetailChild, &status);
        BeginFixedSpanOpcode(&status.span);
        assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == 0x81e2aeu &&
               status.child == 6u && status.span.index == status.span.count &&
               !status.span.remaining);
        FinishStatusChild(&status.span, state, 0xe2aeu);
        STAGED_COMMAND_PLAN(clock, window);
    } else {
        assert(clock->child == 2u && site == 0x81d0c1u && target == 0x81e503u);
        BattleWindowClock window = {0};
        window.span.cpu = clock->span.cpu;
        window.span.bank = 0x810000u;
        window.whole_window = true;
        window.fill_count = 13u;
        window.rows_left = 4u;
        SetBattleWindowPhase(&window, WINDOW_SETUP);
        const Lufia2Memory memory = {BattleWindowRead, BattleWindowWrite, &window, NULL,
                                     NULL};
        const Lufia2ExecutionResult result = Lufia2BattleWindow(&memory, state);
        BeginFixedSpanOpcode(&window.span);
        assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == 0x81e541u &&
               window.span.index == window.span.count && !window.span.remaining);
        FinishStatusChild(&window.span, state, 0xe541u);
        STAGED_COMMAND_PLAN(clock, end);
    }
    ++clock->child;
    return 1u;
}

static unsigned StatusDigitCycleLimit(unsigned value) {
    if (value >= 1000u)
        value = 999u;
    return 192u + 28u * (value / 100u + (value % 100u) / 10u);
}

static unsigned StagedCommandCycleLimit(const CpuState *cpu, unsigned record) {
    const uint8_t *party = cpu->ram + record;
    const unsigned level = party[0xeu];
    const unsigned hp = party[0x11u] | (unsigned)party[0x12u] << 8;
    const unsigned mp = party[0x13u] | (unsigned)party[0x14u] << 8;
    const unsigned gauge =
        BATTLE_MULTIPLY_CYCLE_LIMIT + BATTLE_DIVIDE_CYCLE_LIMIT + 264u;
    return 128u + 1520u + 700u + 64u + 28u * (level / 100u + (level % 100u) / 10u) +
           StatusDigitCycleLimit(hp) + StatusDigitCycleLimit(mp) + 3u * gauge;
}

RecompReturn Lufia2TimedStagedCommand(CpuState *cpu) {
    const uint32_t entry = 0x81d081u;
    ActorBridgeFrame frame = {cpu->S, cpu->host_return_valid, UINT32_MAX};
    unsigned record = 0u;
    if (!cpu->ram || cpu->DB != 0x7eu || cpu->D || cpu->_flag_D || cpu->m_flag != 1u)
        return Lufia2BridgeFallback(cpu, &frame, cpu->PB == 1u ? 0x01d081u : entry);
    const unsigned slot = cpu->ram[0x1be8u] | (unsigned)cpu->ram[0x1be9u] << 8;
    if (!cpu->_flag_C && !BattleStatusRecordSupported(cpu, 2u * slot, &record))
        return Lufia2BridgeFallback(cpu, &frame, entry);
    const unsigned cycles = cpu->_flag_C ? 128u : StagedCommandCycleLimit(cpu, record);
    const unsigned master = 8u * cycles;
    const unsigned room = master + 40u * (master / 1324u + 2u);
    if (!BattleQuietClockSupported(cpu, entry, 0x81d0c6u, 2u, false, room) ||
        !Lufia2DecompFrameRangeQuiet(0x81d12eu, 0x81d12fu) ||
        (!cpu->_flag_C && (!Lufia2DecompFrameRangeAllows(0x81e1b5u, 0x81e2afu, Lufia2BattleStatusStepHookOwned) ||
                           !Lufia2DecompFrameRangeQuiet(0x81e2afu, 0x81e38fu) ||
                           !Lufia2DecompFrameRangeAllows(0x81e503u, 0x81e593u, Lufia2BattleFrameEndsHookOwned) ||
                           !Lufia2DecompFrameRangeAllows(0x81e808u, 0x81e835u, Lufia2DecimalDigitsHookOwned) ||
                           !Lufia2DecompFrameRangeAllows(0x80834cu, 0x808378u, Lufia2BattleMultiplyHookOwned) ||
                           !Lufia2DecompFrameRangeQuiet(0x808378u, 0x808450u))))
        return Lufia2BridgeFallback(cpu, &frame, cpu->PB == 1u ? 0x01d081u : entry);
    if (frame.hrv)
        frame.host_return_pc24 = Lufia2DecompFramePairedReturnPc(cpu, entry);
    StagedCommandClock clock = {0};
    clock.span.cpu = cpu;
    clock.span.bank = 0x810000u;
    clock.record = record;
    STAGED_COMMAND_PLAN(&clock, begin);
    const Lufia2Memory memory = {StagedCommandRead, StagedCommandWrite, &clock, NULL,
                                 NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result =
        Lufia2BattleRefreshStagedCommand(&memory, &state, StagedCommandChild, &clock);
    BeginFixedSpanOpcode(&clock.span);
    assert(clock.span.index == clock.span.count && !clock.span.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    if (result.flow == LUFIA2_EXECUTION_BOUNDARY) {
        assert(result.pc == 0x81cc93u && clock.child == 1u);
        return interp_tier_dispatch_tail(cpu, result.pc, result.pc, frame.entry_s,
                                         frame.hrv);
    }
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == 0x81d0c5u &&
           clock.child == 3u);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}

#undef STAGED_COMMAND_PLAN

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS) && defined(LUFIA2_HAVE_NATIVE_MENU_LEAVES) && defined(LUFIA2_HAVE_NATIVE_BATTLE_STATUS) && defined(LUFIA2_HAVE_NATIVE_FILLED_WINDOWS)
#include "battle_clock_common.h"

static const FixedSpanOpcode battle_fill_begin[] = {
    {0xe7d2u, 1u, 3u, 1u}, {0xe7d3u, 2u, 2u, 0u},
    {0xe7d5u, 1u, 3u, 1u}, {0xe7d6u, 1u, 4u, 1u},
    {0xe7d7u, 3u, 5u, 2u}, {0xe7dau, 3u, 4u, 1u},
    {0xe7ddu, 3u, 4u, 1u}};
static const FixedSpanOpcode battle_fill_width[] = {
    {0xe7e0u, 2u, 3u, 0u}, {0xe7e2u, 3u, 5u, 2u},
    {0xe7e5u, 3u, 3u, 0u}, {0xe7e8u, 1u, 2u, 0u},
    {0xe7e9u, 3u, 5u, 2u}};
static const FixedSpanOpcode battle_fill_cell[] = {
    {0xe7ecu, 3u, 7u, 2u}, {0xe7efu, 1u, 2u, 0u},
    {0xe7f0u, 1u, 2u, 0u}, {0xe7f1u, 1u, 2u, 0u},
    {0xe7f2u, 2u, 3u, 0u}};
static const FixedSpanOpcode battle_fill_last_cell[] = {
    {0xe7ecu, 3u, 7u, 2u}, {0xe7efu, 1u, 2u, 0u},
    {0xe7f0u, 1u, 2u, 0u}, {0xe7f1u, 1u, 2u, 0u},
    {0xe7f2u, 2u, 2u, 0u}};
static const FixedSpanOpcode battle_fill_row[] = {
    {0xe7f4u, 3u, 5u, 2u}, {0xe7f7u, 1u, 2u, 0u},
    {0xe7f8u, 3u, 3u, 0u}, {0xe7fbu, 1u, 2u, 0u},
    {0xe7fcu, 3u, 5u, 2u}, {0xe7ffu, 2u, 3u, 0u},
    {0xe801u, 3u, 6u, 2u}, {0xe804u, 2u, 3u, 0u}};
static const FixedSpanOpcode battle_fill_last_row[] = {
    {0xe7f4u, 3u, 5u, 2u}, {0xe7f7u, 1u, 2u, 0u},
    {0xe7f8u, 3u, 3u, 0u}, {0xe7fbu, 1u, 2u, 0u},
    {0xe7fcu, 3u, 5u, 2u}, {0xe7ffu, 2u, 3u, 0u},
    {0xe801u, 3u, 6u, 2u}, {0xe804u, 2u, 2u, 0u}};
static const FixedSpanOpcode battle_fill_finish[] = {{0xe806u, 1u, 4u, 1u}};

typedef enum BattleFillPhase {
    FILL_BEGIN, FILL_WIDTH, FILL_CELL, FILL_ROW, FILL_FINISH
} BattleFillPhase;

typedef struct BattleFillClock {
    FixedSpanClock span;
    BattleFillPhase phase;
    unsigned columns, cells_left, rows_left;
} BattleFillClock;

static void SetBattleFillPhase(BattleFillClock *clock, BattleFillPhase phase) {
    const FixedSpanOpcode *timing = battle_fill_finish;
    unsigned count = 1u;
    switch (phase) {
    case FILL_BEGIN:
        timing = battle_fill_begin;
        count = 7u;
        break;
    case FILL_WIDTH:
        timing = battle_fill_width;
        count = 5u;
        break;
    case FILL_CELL:
        timing = clock->cells_left == 1u ? battle_fill_last_cell : battle_fill_cell;
        count = 5u;
        break;
    case FILL_ROW:
        timing = clock->rows_left == 1u ? battle_fill_last_row : battle_fill_row;
        count = 8u;
        break;
    case FILL_FINISH:
        break;
    }
    clock->phase = phase;
    clock->span.timing = timing;
    clock->span.count = count;
    clock->span.index = 0u;
}

static void PrepareBattleFillAccess(BattleFillClock *clock) {
    BeginFixedSpanOpcode(&clock->span);
    if (clock->span.index != clock->span.count || clock->span.remaining)
        return;
    BattleFillPhase next;
    switch (clock->phase) {
    case FILL_BEGIN:
        next = FILL_WIDTH;
        break;
    case FILL_WIDTH:
        clock->cells_left = clock->columns;
        next = FILL_CELL;
        break;
    case FILL_CELL:
        next = --clock->cells_left ? FILL_CELL : FILL_ROW;
        break;
    default:
        assert(clock->phase == FILL_ROW);
        next = --clock->rows_left ? FILL_WIDTH : FILL_FINISH;
        break;
    }
    SetBattleFillPhase(clock, next);
}

static uint8_t BattleFillRead(void *context, uint32_t address) {
    BattleFillClock *clock = context;
    PrepareBattleFillAccess(clock);
    return FixedSpanRead(&clock->span, address);
}

static void BattleFillWrite(void *context, uint32_t address, uint8_t value) {
    BattleFillClock *clock = context;
    PrepareBattleFillAccess(clock);
    FixedSpanWrite(&clock->span, address, value);
}

RecompReturn Lufia2TimedBattleFill(CpuState *cpu) {
    const uint32_t entry = 0x81e7d2u;
    ActorBridgeFrame frame = {cpu->S, cpu->host_return_valid, UINT32_MAX};
    const unsigned columns = cpu->ram ? cpu->ram[0x09f2u] : 0u;
    const unsigned rows = cpu->ram ? cpu->ram[0x09f3u] : 0u;
    const unsigned end = cpu->X + (rows ? rows - 1u : 0u) * 64u + columns * 2u;
    const unsigned master = 8u * (128u + rows * (64u + columns * 24u));
    const unsigned room = master + 40u * (master / 1324u + 2u);
    if (!columns || !rows || cpu->_flag_D || cpu->m_flag != 1u ||
        !BattleWindowOutputSupported(cpu->X, end) ||
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_FILL_STEPS)
        !BattleQuietClockAllows(cpu, entry, 0x81e808u, 2u, false, room,
            Lufia2BattleFillCellsHookOwned))
#else
        !BattleQuietClockSupported(cpu, entry, 0x81e808u, 2u, false, room))
#endif
        return Lufia2BridgeFallback(cpu, &frame, cpu->PB == 1u ? 0x01e7d2u : entry);
    if (frame.hrv)
        frame.host_return_pc24 = Lufia2DecompFramePairedReturnPc(cpu, entry);
    BattleFillClock clock = {0};
    clock.span.cpu = cpu;
    clock.span.bank = 0x810000u;
    clock.columns = columns;
    clock.rows_left = rows;
    SetBattleFillPhase(&clock, FILL_BEGIN);
    const Lufia2Memory memory = {BattleFillRead, BattleFillWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2BattleFillRect(&memory, &state);
    BeginFixedSpanOpcode(&clock.span);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == 0x81e807u);
    assert(clock.phase == FILL_FINISH && clock.span.index == clock.span.count &&
           !clock.span.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}

#define FILLED_WINDOW_BEGIN(pc)                                                        \
    {{pc, 1u, 4u, 2u}, {pc + 1u, 2u, 3u, 0u}, {pc + 3u, 1u, 2u, 0u},               \
     {pc + 4u, 1u, 2u, 0u}, {pc + 5u, 3u, 3u, 0u}, {pc + 8u, 1u, 2u, 0u},          \
     {pc + 9u, 3u, 3u, 0u}, {pc + 12u, 3u, 5u, 2u}, {pc + 15u, 2u, 3u, 0u},        \
     {pc + 17u, 3u, 6u, 2u}}
#define FILLED_WINDOW_MIDDLE(pc)                                                       \
    {{pc + 20u, 3u, 3u, 0u}, {pc + 23u, 3u, 5u, 2u},                                \
     {pc + 26u, 1u, 5u, 2u}, {pc + 27u, 3u, 6u, 2u}}

static const FixedSpanOpcode filled_window_begin[][10] = {
    FILLED_WINDOW_BEGIN(0xe38fu), FILLED_WINDOW_BEGIN(0xe3aeu),
    FILLED_WINDOW_BEGIN(0xe3cdu)};
static const FixedSpanOpcode filled_window_middle[][4] = {
    FILLED_WINDOW_MIDDLE(0xe38fu), FILLED_WINDOW_MIDDLE(0xe3aeu),
    FILLED_WINDOW_MIDDLE(0xe3cdu)};
#undef FILLED_WINDOW_BEGIN
#undef FILLED_WINDOW_MIDDLE

static const FixedSpanOpcode filled_window_fill_return[] = {{0xe807u, 1u, 6u, 2u}};
static const FixedSpanOpcode filled_window_frame_return[] = {{0xe541u, 1u, 6u, 2u}};

typedef enum FilledWindowPhase {
    FILLED_WINDOW_BEGIN,
    FILLED_WINDOW_FILL,
    FILLED_WINDOW_FILL_RETURN,
    FILLED_WINDOW_MIDDLE,
    FILLED_WINDOW_FRAME,
    FILLED_WINDOW_FRAME_RETURN
} FilledWindowPhase;

typedef struct FilledWindowClock {
    FixedSpanClock span;
    BattleFillClock fill;
    BattleWindowClock window;
    FilledWindowPhase phase;
    unsigned kind;
} FilledWindowClock;

static void SetFilledWindowPlan(FilledWindowClock *clock, FilledWindowPhase phase,
                                 const FixedSpanOpcode *timing, unsigned count) {
    clock->phase = phase;
    clock->span.timing = timing;
    clock->span.count = count;
    clock->span.index = 0u;
}

static FixedSpanClock *PrepareFilledWindowAccess(FilledWindowClock *clock) {
    for (;;) {
        if (clock->phase == FILLED_WINDOW_FILL) {
            BeginFixedSpanOpcode(&clock->fill.span);
            if (clock->fill.phase != FILL_FINISH ||
                clock->fill.span.index != clock->fill.span.count ||
                clock->fill.span.remaining) {
                PrepareBattleFillAccess(&clock->fill);
                return &clock->fill.span;
            }
            SetFilledWindowPlan(clock, FILLED_WINDOW_FILL_RETURN,
                                filled_window_fill_return, 1u);
        } else if (clock->phase == FILLED_WINDOW_FRAME) {
            BeginFixedSpanOpcode(&clock->window.span);
            if (clock->window.phase != WINDOW_FINISH ||
                clock->window.span.index != clock->window.span.count ||
                clock->window.span.remaining) {
                PrepareBattleWindowAccess(&clock->window);
                return &clock->window.span;
            }
            SetFilledWindowPlan(clock, FILLED_WINDOW_FRAME_RETURN,
                                filled_window_frame_return, 1u);
        }
        BeginFixedSpanOpcode(&clock->span);
        if (clock->span.index != clock->span.count || clock->span.remaining)
            return &clock->span;
        switch (clock->phase) {
        case FILLED_WINDOW_BEGIN:
            clock->phase = FILLED_WINDOW_FILL;
            SetBattleFillPhase(&clock->fill, FILL_BEGIN);
            break;
        case FILLED_WINDOW_FILL_RETURN:
            SetFilledWindowPlan(clock, FILLED_WINDOW_MIDDLE,
                                filled_window_middle[clock->kind], 4u);
            break;
        default:
            assert(clock->phase == FILLED_WINDOW_MIDDLE);
            clock->phase = FILLED_WINDOW_FRAME;
            SetBattleWindowPhase(&clock->window, WINDOW_SETUP);
            break;
        }
    }
}

static uint8_t FilledWindowRead(void *context, uint32_t address) {
    return FixedSpanRead(PrepareFilledWindowAccess(context), address);
}

static void FilledWindowWrite(void *context, uint32_t address, uint8_t value) {
    FixedSpanWrite(PrepareFilledWindowAccess(context), address, value);
}

RecompReturn Lufia2TimedFilledWindow(CpuState *cpu, unsigned kind) {
    static const uint32_t entries[] = {0x81e38fu, 0x81e3aeu, 0x81e3cdu};
    const uint32_t entry = entries[kind];
    ActorBridgeFrame frame = {cpu->S, cpu->host_return_valid, UINT32_MAX};
    const unsigned columns = cpu->ram ? cpu->ram[0x09f2u] : 0u;
    const unsigned rows = cpu->ram ? cpu->ram[0x09f3u] : 0u;
    const unsigned end = cpu->X + (rows + 1u) * 64u + 2u * (columns + 2u);
    const unsigned cycles = 768u + rows * (160u + columns * 24u) + columns * 48u;
    const unsigned master = cycles * 8u;
    const unsigned room = master + 40u * (master / 1324u + 2u);
    if (cpu->DB != 0x7eu || !columns || !rows || cpu->_flag_D ||
        cpu->m_flag != 1u || !BattleWindowOutputSupported(cpu->X, end) ||
        !BattleQuietClockSupported(cpu, entry, entry + 31u, 3u, false, room) ||
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_FILL_STEPS)
        !Lufia2DecompFrameRangeAllows(0x81e7d2u, 0x81e808u, Lufia2BattleFillCellsHookOwned) ||
#else
        !Lufia2DecompFrameRangeQuiet(0x81e7d2u, 0x81e808u) ||
#endif
        !Lufia2DecompFrameRangeAllows(0x81e503u, 0x81e593u, Lufia2BattleFrameEndsHookOwned))
        return Lufia2BridgeFallback(cpu, &frame,
                                   cpu->PB == 1u ? entry & 0x7fffffu : entry);
    if (frame.hrv)
        frame.host_return_pc24 = Lufia2DecompFramePairedReturnPc(cpu, entry);
    FilledWindowClock clock = {0};
    clock.kind = kind;
    clock.span.cpu = clock.fill.span.cpu = clock.window.span.cpu = cpu;
    clock.span.bank = clock.fill.span.bank = clock.window.span.bank = 0x810000u;
    clock.fill.columns = clock.window.fill_count = columns;
    clock.fill.rows_left = clock.window.rows_left = rows;
    clock.window.whole_window = true;
    SetFilledWindowPlan(&clock, FILLED_WINDOW_BEGIN, filled_window_begin[kind], 10u);
    const Lufia2Memory memory = {FilledWindowRead, FilledWindowWrite, &clock, NULL,
                                 NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result =
        kind == 0u   ? Lufia2BattleDrawBlankWindow(&memory, &state)
        : kind == 1u ? Lufia2BattleWindowE3AE(&memory, &state)
                     : Lufia2BattleWindowE3CD(&memory, &state);
    BeginFixedSpanOpcode(&clock.span);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == entry + 30u);
    assert(clock.phase == FILLED_WINDOW_FRAME_RETURN &&
           clock.span.index == clock.span.count && !clock.span.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    return Lufia2BridgeReturnTimedLongCall(cpu, &frame, result.pc);
}
#endif
#endif

#if defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_STEPS)
#include "lufia2/battle_input_steps.h"


enum { BATTLE_INPUT_CLOCK_BUDGET = 512u };

void Lufia2BattleInputClockHook(CpuState *cpu, uint32_t entry);

bool Lufia2DecompBattleInputHookOwned(uint32_t pc, InterpPreOpcodeHook hook) {
    return hook == Lufia2BattleInputClockHook &&
        (pc == 0x85ec9au || pc == 0x85ecbdu);
}

static bool BattleInputHooksAllow(uint32_t entry) {
    return (entry != 0x85ec9au || Lufia2DecompFrameRangeAllows(
                0x85ec9au, 0x85ecb7u, Lufia2DecompBattleInputHookOwned)) &&
        Lufia2DecompFrameRangeAllows(
            entry == 0x85ec9au ? 0x85ecceu : entry,
            0x85ecdbu, Lufia2DecompBattleInputHookOwned);
}

typedef struct BattleInputClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[20];
    unsigned count, opcodes, progress_mask, stage;
    uint8_t held_high;
    bool resume, enabled, start_pressed;
} BattleInputClock;

static void InputClockAppend(BattleInputClock *clock,
    uint16_t pc, uint8_t fetched, uint8_t cycles, uint8_t data_bytes) {
    assert(clock->count < 20u);
    clock->timing[clock->count++] =
        (FixedSpanOpcode){pc, fetched, cycles, data_bytes};
}

static void InputClockBegin(BattleInputClock *clock, CpuState *cpu) {
    clock->span = (FixedSpanClock){0};
    clock->span.cpu = cpu;
    clock->span.bank = 0x850000u;
    clock->span.timing = clock->timing;
    clock->span.count = clock->count;
}

static void InputClockStartPress(BattleInputClock *clock) {
    const uint16_t first = clock->resume ? 0xecbdu : 0xec9fu;
    InputClockAppend(clock, first, 2u, 3u, 1u);
    InputClockAppend(clock, (uint16_t)(first + 2u), 2u, 3u, 1u);
    InputClockAppend(clock, (uint16_t)(first + 4u), 2u, 2u, 0u);
}

static void InputClockFilter(BattleInputClock *clock) {
    InputClockAppend(clock, 0xecceu, 2u, 3u, 0u);
    InputClockAppend(clock, 0xecd0u, 2u, 4u, 2u);
    InputClockAppend(clock, 0xecd2u, 2u, 4u, 2u);
    InputClockAppend(clock, 0xecd4u, 2u, 7u, 4u);
    InputClockAppend(clock, 0xecd6u, 2u, 4u, 2u);
    InputClockAppend(clock, 0xecd8u, 2u, 3u, 0u);
}

static void InputClockSavePause(BattleInputClock *clock) {
    InputClockAppend(clock, 0xeca7u, 2u, 5u, 2u);
    InputClockAppend(clock, 0xeca9u, 2u, 3u, 1u);
    InputClockAppend(clock, 0xecabu, 1u, 3u, 1u);
    InputClockAppend(clock, 0xecacu, 3u, 4u, 1u);
    InputClockAppend(clock, 0xecafu, 1u, 3u, 1u);
    InputClockAppend(clock, 0xecb0u, 2u, 2u, 0u);
    InputClockAppend(clock, 0xecb2u, 2u, 5u, 2u);
    InputClockAppend(clock, 0xecb4u, 3u, 4u, 1u);
}

static void InputClockRestorePause(BattleInputClock *clock) {
    InputClockAppend(clock, 0xecc5u, 2u, 5u, 2u);
    InputClockAppend(clock, 0xecc7u, 1u, 4u, 1u);
    InputClockAppend(clock, 0xecc8u, 3u, 4u, 1u);
    InputClockAppend(clock, 0xeccbu, 1u, 4u, 1u);
    InputClockAppend(clock, 0xecccu, 2u, 3u, 1u);
}

static void InputClockPrepare(BattleInputClock *clock) {
    BeginFixedSpanOpcode(&clock->span);
    if (clock->span.index != clock->span.count)
        return;
    assert(clock->opcodes + clock->count <= 15u);
    clock->progress_mask |= clock->span.progress_mask << clock->opcodes;
    clock->opcodes += clock->count;
    clock->count = 0u;
    if (!clock->stage) {
        InputClockAppend(clock, 0xec9du, 2u, clock->enabled ? 2u : 3u, 0u);
        if (clock->enabled) {
            InputClockStartPress(clock);
            clock->stage = 1u;
        } else {
            InputClockFilter(clock);
            clock->stage = 2u;
        }
    } else if (clock->stage == 1u) {
        InputClockAppend(clock, clock->resume ? 0xecc3u : 0xeca5u,
            2u, clock->start_pressed ? 2u : 3u, 0u);
        if (clock->start_pressed) {
            if (clock->resume) {
                InputClockRestorePause(clock);
                InputClockFilter(clock);
            } else {
                InputClockSavePause(clock);
            }
        } else if (!clock->resume) {
            InputClockFilter(clock);
        }
        clock->stage = 2u;
    } else {
        clock->stage = 3u;
        return;
    }
    InputClockBegin(clock, clock->span.cpu);
}

static uint8_t InputClockRead(void *context, uint32_t address) {
    BattleInputClock *clock = context;
    InputClockPrepare(clock);
    assert(clock->stage != 3u);
    BeginFixedSpanOpcode(&clock->span);
    const uint16_t pc = clock->span.timing[clock->span.index].pc;
    const uint8_t value = FixedSpanRead(&clock->span, address);
    if (!clock->stage)
        clock->enabled = value != 0u;
    if (clock->stage == 1u) {
        const uint16_t first = clock->resume ? 0xecbdu : 0xec9fu;
        if (pc == first)
            clock->held_high = value;
        if (pc == first + 2u)
            clock->start_pressed = (clock->held_high & value & 0x10u) != 0u;
    }
    return value;
}

static void InputClockWrite(void *context, uint32_t address, uint8_t value) {
    BattleInputClock *clock = context;
    InputClockPrepare(clock);
    assert(clock->stage != 3u);
    FixedSpanWrite(&clock->span, address, value);
}

static bool InputClockSupported(const CpuState *cpu, uint32_t entry) {
    if ((entry != 0x85ec9au && entry != 0x85ecbdu) || cpu->D ||
        cpu->m_flag != 1u || cpu->x_flag ||
        ((cpu->DB & 0x7fu) >= 0x40u && cpu->DB != 0x7eu && cpu->DB != 0x7fu) ||
        !Lufia2DecompFrameReturnCpuReady() ||
        cpu->master_cycles > UINT64_MAX - BATTLE_INPUT_CLOCK_BUDGET ||
        cpu->coprocessor_master_cycles != cpu->master_cycles)
        return false;
    uint64_t phase, refresh_clock;
    snes_refresh_state_get(&phase, &refresh_clock);
    if (phase >= 1364u || refresh_clock != cpu->master_cycles ||
        !g_snes || g_snes->vPos >= 262u)
        return false;
    const unsigned fence = !g_snes->hdmaBeamOff && g_snes->vPos < 225u
        ? 1024u : 1364u;
    const bool within_line = Lufia2BridgeTimedStepWindowSupported(cpu, entry,
        0x1ffbu, true, fence - BATTLE_INPUT_CLOCK_BUDGET - 1u,
        BATTLE_INPUT_CLOCK_BUDGET);
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_INPUT_WINDOW)
    const bool window = within_line || Lufia2BridgeOpcodeWindowSupported(cpu, entry,
        BATTLE_INPUT_CLOCK_BUDGET, 0x1ffbu, false, false);
#else
    const bool window = within_line;
#endif
    return window && BattleInputHooksAllow(entry);
}

void Lufia2BattleInputClockHook(CpuState *cpu, uint32_t entry) {
    if (!InputClockSupported(cpu, entry))
        return;
    BattleInputClock clock = {0};
    clock.resume = entry == 0x85ecbdu;
    if (clock.resume) {
        clock.stage = 1u;
        InputClockStartPress(&clock);
    } else {
        InputClockAppend(&clock, 0xec9au, 3u, 4u, 1u);
    }
    InputClockBegin(&clock, cpu);
    const Lufia2Memory memory = {InputClockRead, InputClockWrite, &clock, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = clock.resume
        ? Lufia2BattlePauseAfterWait(&memory, &state)
        : Lufia2BattleInputAfterWait(&memory, &state);
    assert(!clock.span.remaining);
    while (clock.stage != 3u) {
        InputClockPrepare(&clock);
        assert(!clock.span.remaining);
    }
    assert(result.flow == LUFIA2_EXECUTION_BOUNDARY && clock.opcodes <= 15u);
    Lufia2BridgeStoreCpuState(cpu, &state);
    Lufia2DecompFrameReturnComplete(clock.opcodes, clock.progress_mask);
    interp_bridge_pre_opcode_redirect(result.pc);
}
#endif
#endif

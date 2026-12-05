#include "menu_rectangle_timing.h"

#if defined(LUFIA2_HAVE_NATIVE_FRAME_RETURNS)
#include "bridge_call_frame.h"
#include "cpu_state_adapter.h"
#include "fixed_span_window.h"
#include "lufia2/menu.h"

enum {
    MENU_LAYER_TILES = 32u,
    MENU_RECTANGLE_CLOCK_CAPACITY = 16u + MENU_LAYER_TILES * (8u + MENU_LAYER_TILES * 6u)
};

typedef struct MenuRectangleClock {
    FixedSpanClock span;
    FixedSpanOpcode timing[MENU_RECTANGLE_CLOCK_CAPACITY];
} MenuRectangleClock;

static void RectangleOpcode(MenuRectangleClock *clock, uint16_t pc,
                             unsigned fetched, unsigned cycles, unsigned data) {
    assert(clock->span.count < MENU_RECTANGLE_CLOCK_CAPACITY);
    clock->timing[clock->span.count++] =
        (FixedSpanOpcode){pc, (uint8_t)fetched, (uint8_t)cycles, (uint8_t)data};
}

static bool PrepareMenuRectangleClock(MenuRectangleClock *clock, CpuState *cpu) {
    const unsigned columns = cpu->X >> 8u;
    const unsigned rows = cpu->X & 0xffu;
    if (cpu->m_flag || cpu->x_flag || cpu->_flag_D || cpu->D ||
        cpu->host_return_valid != 2u || cpu->S > 0x1ffcu ||
        (cpu->A & 1u) || cpu->A >= 0x0800u || !columns || !rows ||
        (cpu->A & 63u) / 2u + columns > MENU_LAYER_TILES || cpu->A / 64u + rows > MENU_LAYER_TILES ||
        cpu->coprocessor_master_cycles != cpu->master_cycles)
        return false;
    clock->span = (FixedSpanClock){0};
    clock->span.cpu = cpu;
    clock->span.bank = 0x820000u;
    clock->span.timing = clock->timing;
    RectangleOpcode(clock, 0x83b5u, 2u, 4u, 2u);
    RectangleOpcode(clock, 0x83b7u, 2u, 4u, 2u);
    RectangleOpcode(clock, 0x83b9u, 2u, 4u, 2u);
    RectangleOpcode(clock, 0x83bbu, 1u, 2u, 0u);
    RectangleOpcode(clock, 0x83bcu, 2u, 3u, 0u);
    RectangleOpcode(clock, 0x83beu, 2u, 3u, 1u);
    RectangleOpcode(clock, 0x83c0u, 1u, 3u, 0u);
    RectangleOpcode(clock, 0x83c1u, 2u, 3u, 1u);
    RectangleOpcode(clock, 0x83c3u, 2u, 3u, 0u);
    RectangleOpcode(clock, 0x83c5u, 1u, 3u, 1u);
    RectangleOpcode(clock, 0x83c6u, 2u, 3u, 0u);
    RectangleOpcode(clock, 0x83c8u, 2u, 2u, 0u);
    RectangleOpcode(clock, 0x83cau, 1u, 3u, 1u);
    RectangleOpcode(clock, 0x83cbu, 1u, 4u, 1u);
    RectangleOpcode(clock, 0x83ccu, 2u, 3u, 0u);
    for (unsigned row = 0u; row < rows; ++row) {
        RectangleOpcode(clock, 0x83ceu, 2u, 4u, 2u);
        RectangleOpcode(clock, 0x83d0u, 2u, 4u, 2u);
        for (unsigned column = 0u; column < columns; ++column) {
            RectangleOpcode(clock, 0x83d2u, 3u, 7u, 2u);
            RectangleOpcode(clock, 0x83d5u, 3u, 7u, 2u);
            RectangleOpcode(clock, 0x83d8u, 1u, 2u, 0u);
            RectangleOpcode(clock, 0x83d9u, 1u, 2u, 0u);
            RectangleOpcode(clock, 0x83dau, 1u, 2u, 0u);
            RectangleOpcode(clock, 0x83dbu, 2u, column + 1u < columns ? 3u : 2u, 0u);
        }
        RectangleOpcode(clock, 0x83ddu, 2u, 4u, 2u);
        RectangleOpcode(clock, 0x83dfu, 1u, 2u, 0u);
        RectangleOpcode(clock, 0x83e0u, 3u, 3u, 0u);
        RectangleOpcode(clock, 0x83e3u, 2u, 4u, 2u);
        RectangleOpcode(clock, 0x83e5u, 2u, 7u, 4u);
        RectangleOpcode(clock, 0x83e7u, 2u, row + 1u < rows ? 3u : 2u, 0u);
    }
    RectangleOpcode(clock, 0x83e9u, 1u, 4u, 1u);
    return Lufia2FixedSpanFitsBeforeBlankEdge(&clock->span, 0x8283b5u, 0x8283eau);
}

RecompReturn Lufia2TimedMenuRectangle(CpuState *cpu) {
    const ActorBridgeFrame frame = Lufia2BridgeEnterFrame(cpu);
    MenuRectangleClock clock = {0};
    if (!PrepareMenuRectangleClock(&clock, cpu))
        return Lufia2BridgeFallback(cpu, &frame, 0x8283b5u);
    const Lufia2Memory memory = {FixedSpanRead, FixedSpanWrite, &clock.span, NULL, NULL};
    Lufia2CpuState state;
    Lufia2BridgeLoadCpuState(cpu, &state);
    const Lufia2ExecutionResult result = Lufia2MenuClearLayerRectangle(&memory, &state);
    BeginFixedSpanOpcode(&clock.span);
    assert(result.flow == LUFIA2_EXECUTION_RETURNED && result.pc == 0x8283eau &&
        clock.span.index == clock.span.count && !clock.span.remaining);
    Lufia2BridgeStoreCpuState(cpu, &state);
    return Lufia2BridgeReturnTimedMenuCall(cpu, &frame, result.pc);
}
#endif

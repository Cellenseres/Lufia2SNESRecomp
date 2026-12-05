#include "phase_boundaries.h"

#include "lufia2/sound_phase.h"
#include "lufia2/menu_input_phase.h"

#include "phase_boundary_bus.h"

int Lufia2DecompRunRequestBoundary(
    Interp816 *registers, uint32_t pc, uint8_t opcode) {
    static const PhaseBoundary boundaries[] = {
        {0x80953bu, 0x48u, 1u, 3u, 15u},
        {0x80953cu, 0x08u, 1u, 3u, 15u},
        {0x80953du, 0xe2u, 2u, 3u, 15u},
        {0x80953fu, 0xc2u, 2u, 3u, 15u},
        {0x809541u, 0xc9u, 2u, 2u, 10u},
        {0x809543u, 0xb0u, 2u, 2u, 15u},
        {0x809545u, 0x8fu, 4u, 5u, 10u},
        {0x809549u, 0xa9u, 2u, 2u, 10u},
        {0x80954bu, 0x20u, 3u, 6u, 15u},
        {0x80954eu, 0x20u, 3u, 6u, 15u},
        {0x809551u, 0x28u, 1u, 4u, 15u},
        {0x809552u, 0x68u, 1u, 4u, 15u},
        {0x809553u, 0x6bu, 1u, 6u, 15u},
        {0x8099fdu, 0x08u, 1u, 3u, 15u},
        {0x8099feu, 0xe2u, 2u, 3u, 15u},
        {0x809a00u, 0x8fu, 4u, 5u, 10u},
        {0x809a04u, 0x8fu, 4u, 5u, 10u},
        {0x809a08u, 0x28u, 1u, 4u, 15u},
        {0x809a09u, 0x60u, 1u, 6u, 15u},
        {0x829313u, 0xadu, 3u, 4u, 2u},
        {0x829316u, 0xf0u, 2u, 2u, 2u},
        {0x829318u, 0xa9u, 2u, 2u, 2u},
        {0x82931au, 0x8du, 3u, 4u, 2u},
        {0x82931du, 0xa9u, 2u, 2u, 2u},
        {0x82931fu, 0x85u, 2u, 3u, 2u},
        {0x829321u, 0xa0u, 3u, 2u, 2u},
        {0x829324u, 0xa2u, 3u, 2u, 2u},
        {0x829327u, 0x22u, 4u, 8u, 2u},
        {0x82932bu, 0xa9u, 2u, 2u, 2u},
        {0x82932du, 0x04u, 2u, 5u, 2u},
        {0x82932fu, 0x60u, 1u, 6u, 2u},
    };
    if (registers->e || registers->k != (uint8_t)(pc >> 16) ||
        registers->pc != (uint16_t)pc || pc < 0x80953bu || pc > 0x82932fu ||
        (pc > 0x809a09u && pc < 0x829313u) || registers->waiting || registers->stopped ||
        registers->nmiWanted || registers->irqWanted)
        return 0;
    const PhaseBoundary *boundary = FindPhaseBoundary(boundaries,
        sizeof boundaries / sizeof boundaries[0], registers, pc, opcode);
    if (!boundary)
        return 0;
    Lufia2CpuState state = BufferSpanLoadState(registers);
    PhaseBoundaryBus bus = {registers, UINT32_MAX, UINT32_MAX, 0u, false, false};
    if (opcode == 0xa0u || opcode == 0xa2u) {
        bus.word_low = pc + 1u;
        bus.word_high = pc + 2u;
    }
    const Lufia2Memory memory = {
        PhaseBoundaryRead, PhaseBoundaryWrite, &bus, NULL, NULL};
    FetchPhaseOpcode(registers, pc, opcode == 0xa0u || opcode == 0xa2u ? 1u : boundary->length);
    unsigned cycles = boundary->cycles;
    if (opcode == 0x85u || opcode == 0x04u)
        cycles += (registers->dp & 0xffu) != 0u;
    if (opcode == 0xa0u || opcode == 0xa2u)
        cycles += !registers->xf;
    if (opcode == 0x48u || opcode == 0x68u)
        cycles += !registers->mf;
    const Lufia2ExecutionResult result = pc < 0x820000u
        ? Lufia2SoundCommandStep(&memory, &state, pc)
        : Lufia2MenuWindowStep(&memory, &state, pc);
    if (opcode == 0xb0u || opcode == 0xf0u)
        cycles += result.pc != pc + 2u;
    StorePhaseState(registers, &state, result.pc, (uint8_t)cycles);
    return (int)cycles;
}

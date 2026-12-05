#include "phase_boundaries.h"

#include "lufia2/menu_input_phase.h"

#include "phase_boundary_bus.h"

int Lufia2DecompRunMenuInputBoundary(
    Interp816 *registers, uint32_t pc, uint8_t opcode) {
    static const PhaseBoundary boundaries[] = {
        {0x828b08u, 0xc9u, 2u, 2u, 15u},
        {0x828b0au, 0xd0u, 2u, 2u, 15u},
        {0x828b0cu, 0xaeu, 3u, 4u, 15u},
        {0x828b0fu, 0xcau, 1u, 2u, 15u},
        {0x828b10u, 0xcau, 1u, 2u, 15u},
        {0x828b11u, 0xcau, 1u, 2u, 15u},
        {0x828b12u, 0xcau, 1u, 2u, 15u},
        {0x828b13u, 0xcau, 1u, 2u, 15u},
        {0x828b14u, 0xbdu, 3u, 4u, 15u},
        {0x828b17u, 0x29u, 2u, 2u, 15u},
        {0x828b19u, 0x9du, 3u, 5u, 15u},
        {0x828b1cu, 0x22u, 4u, 8u, 15u},
        {0x828b20u, 0xb0u, 2u, 2u, 15u},
        {0x828b22u, 0x20u, 3u, 6u, 15u},
        {0x828b25u, 0xb0u, 2u, 2u, 15u},
        {0x828b27u, 0xc9u, 2u, 2u, 15u},
        {0x828b29u, 0xd0u, 2u, 2u, 15u},
        {0x828b2bu, 0xbdu, 3u, 4u, 15u},
        {0x828b2eu, 0x0au, 1u, 2u, 15u},
        {0x828b2fu, 0xb0u, 2u, 2u, 15u},
        {0x828b31u, 0x0au, 1u, 2u, 15u},
        {0x828b32u, 0xb0u, 2u, 2u, 15u},
        {0x828b34u, 0x80u, 2u, 3u, 15u},
        {0x828b36u, 0x20u, 3u, 6u, 15u},
        {0x828b39u, 0x20u, 3u, 6u, 15u},
        {0x828b3cu, 0x22u, 4u, 8u, 15u},
        {0x828b40u, 0x80u, 2u, 3u, 15u},
        {0x828b42u, 0xa9u, 2u, 2u, 15u},
        {0x828b44u, 0x60u, 1u, 6u, 15u},
        {0x828b45u, 0xa9u, 2u, 2u, 15u},
        {0x828b47u, 0x60u, 1u, 6u, 15u},
        {0x828b48u, 0xa9u, 2u, 2u, 15u},
        {0x828b4au, 0x60u, 1u, 6u, 15u},
    };
    if (registers->e || registers->k != 0x82u ||
        registers->pc != (uint16_t)pc || pc < 0x828b08u || pc > 0x828b4au ||
        !registers->mf || registers->xf || registers->waiting ||
        registers->stopped || registers->nmiWanted || registers->irqWanted)
        return 0;
    const PhaseBoundary *boundary = FindPhaseBoundary(boundaries,
        sizeof boundaries / sizeof boundaries[0], registers, pc, opcode);
    if (!boundary)
        return 0;
    Lufia2CpuState state = BufferSpanLoadState(registers);
    PhaseBoundaryBus bus = {registers, UINT32_MAX, UINT32_MAX, 0u, false, true};
    if (opcode == 0xaeu) {
        bus.word_low = ((uint32_t)registers->db << 16) | 0x14a9u;
        bus.word_high = bus.word_low + 1u;
    }
    const Lufia2Memory memory = {
        PhaseBoundaryRead, PhaseBoundaryWrite, &bus, NULL, NULL};
    FetchPhaseOpcode(registers, pc, boundary->length);
    unsigned cycles = boundary->cycles;
    if (opcode == 0xaeu)
        cycles += 1u;
    if (opcode == 0xbdu)
        cycles += (0x14c1u >> 8) != ((0x14c1u + registers->x) >> 8);
    if (opcode == 0x9du)
        cycles += 1u;
    const Lufia2ExecutionResult result = Lufia2MenuInputStep(&memory, &state, pc);
    if (opcode == 0xb0u || opcode == 0xd0u)
        cycles += result.pc != pc + 2u;
    StorePhaseState(registers, &state, result.pc, (uint8_t)cycles);
    return (int)cycles;
}

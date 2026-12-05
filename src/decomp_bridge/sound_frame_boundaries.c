#include "phase_boundaries.h"

#include "lufia2/sound_phase.h"

#include "phase_boundary_bus.h"

int Lufia2DecompRunSoundFrameBoundary(
    Interp816 *registers, uint32_t pc, uint8_t opcode) {
    static const PhaseBoundary boundaries[] = {
        {0x8098ecu, 0xb7u, 2u, 6u, 2u},
        {0x8098eeu, 0x8du, 3u, 4u, 2u},
        {0x8098f1u, 0x8au, 1u, 2u, 2u},
        {0x8098f2u, 0x8du, 3u, 4u, 2u},
        {0x8098f5u, 0x09u, 2u, 2u, 2u},
        {0x8098f7u, 0xcdu, 3u, 4u, 2u},
        {0x8098fau, 0xd0u, 2u, 2u, 2u},
        {0x8098fcu, 0xc8u, 1u, 2u, 2u},
        {0x8098fdu, 0xd0u, 2u, 2u, 2u},
        {0x8098ffu, 0xe6u, 2u, 5u, 2u},
        {0x809901u, 0xa0u, 3u, 2u, 2u},
        {0x809904u, 0xcau, 1u, 2u, 2u},
        {0x809905u, 0xd0u, 2u, 2u, 2u},
        {0x809907u, 0xfau, 1u, 4u, 2u},
        {0x809908u, 0xa9u, 2u, 2u, 2u},
        {0x80990au, 0x8du, 3u, 4u, 2u},
        {0x80990du, 0x20u, 3u, 6u, 2u},
        {0x809910u, 0x60u, 1u, 6u, 15u},
        {0x809a0au, 0x08u, 1u, 3u, 15u},
        {0x809a0bu, 0xe2u, 2u, 3u, 15u},
        {0x809a0du, 0xa9u, 2u, 2u, 10u},
        {0x809a0fu, 0xcfu, 4u, 5u, 10u},
        {0x809a13u, 0xd0u, 2u, 2u, 15u},
        {0x809a15u, 0xa9u, 2u, 2u, 10u},
        {0x809a17u, 0xcfu, 4u, 5u, 10u},
        {0x809a1bu, 0xd0u, 2u, 2u, 15u},
        {0x809a1du, 0x7bu, 1u, 2u, 15u},
        {0x809a1eu, 0x8fu, 4u, 5u, 10u},
        {0x809a22u, 0x8fu, 4u, 5u, 10u},
        {0x809a26u, 0xafu, 4u, 5u, 10u},
        {0x809a2au, 0xd0u, 2u, 2u, 15u},
        {0x809a2cu, 0xafu, 4u, 5u, 10u},
        {0x809a30u, 0xd0u, 2u, 2u, 15u},
        {0x809a32u, 0x28u, 1u, 4u, 15u},
        {0x809a33u, 0x60u, 1u, 6u, 15u},
    };
    if (registers->e || registers->k != 0x80u ||
        registers->pc != (uint16_t)pc || pc < 0x8098ecu || pc > 0x809a33u ||
        registers->waiting || registers->stopped ||
        registers->nmiWanted || registers->irqWanted)
        return 0;
    const PhaseBoundary *boundary = FindPhaseBoundary(boundaries,
        sizeof boundaries / sizeof boundaries[0], registers, pc, opcode);
    if (!boundary)
        return 0;
    Lufia2CpuState state = BufferSpanLoadState(registers);
    PhaseBoundaryBus bus = {registers, UINT32_MAX, UINT32_MAX, 0u, false, false};
    if (opcode == 0xb7u) {
        bus.word_low = (uint16_t)(registers->dp + 0x5du);
        bus.word_high = (uint16_t)(bus.word_low + 1u);
    } else if (opcode == 0xa0u) {
        bus.word_low = pc + 1u;
        bus.word_high = pc + 2u;
    }
    const Lufia2Memory memory = {
        PhaseBoundaryRead, PhaseBoundaryWrite, &bus, NULL, NULL};
    FetchPhaseOpcode(registers, pc, opcode == 0xa0u ? 1u : boundary->length);
    unsigned cycles = boundary->cycles;
    if (opcode == 0xb7u || opcode == 0xe6u)
        cycles += (registers->dp & 0xffu) != 0u;
    if (opcode == 0xfau || opcode == 0xa0u)
        cycles += !registers->xf;
    const Lufia2ExecutionResult result = pc < 0x809a0au
        ? Lufia2SoundHeaderStep(&memory, &state, pc)
        : Lufia2SoundReplyStep(&memory, &state, pc);
    if (opcode == 0xd0u)
        cycles += result.pc != pc + 2u;
    StorePhaseState(registers, &state, result.pc, (uint8_t)cycles);
    return (int)cycles;
}

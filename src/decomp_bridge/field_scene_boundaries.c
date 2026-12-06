#include "field_scene_boundaries.h"

#include "buffer_span_bus.h"
#include "lufia2/field_phase.h"

typedef struct FieldBoundary {
    uint32_t pc;
    uint16_t indexed_base;
    uint8_t opcode;
    uint8_t length;
    uint8_t cycles;
    uint8_t modes;
} FieldBoundary;

typedef struct FieldBoundaryBus {
    Interp816 *registers;
    uint32_t word_low;
    uint32_t word_high;
    uint8_t high_byte;
    bool high_pending;
} FieldBoundaryBus;

static uint8_t FieldBoundaryRead(void *context, uint32_t address) {
    FieldBoundaryBus *bus = context;
    Interp816 *registers = bus->registers;
    if (bus->high_pending && address == bus->word_high) {
        bus->high_pending = false;
        return bus->high_byte;
    }
    if (address == bus->word_low && registers->read_word) {
        bus->word_low = UINT32_MAX;
        uint16_t value;
        if (registers->read_word(registers->mem, address, bus->word_high, &value)) {
            bus->high_byte = (uint8_t)(value >> 8);
            bus->high_pending = true;
            return (uint8_t)value;
        }
    }
    return registers->read(registers->mem, address);
}

static void FieldBoundaryWrite(void *context, uint32_t address, uint8_t value) {
    FieldBoundaryBus *bus = context;
    bus->registers->write(bus->registers->mem, address, value);
}

static const FieldBoundary *FindFieldBoundary(const FieldBoundary *boundaries, unsigned count,
    const Interp816 *registers, uint32_t pc, uint8_t opcode) {
    if (registers->e || registers->k != 0x83u || registers->pc != (uint16_t)pc ||
        pc < boundaries[0].pc || pc > boundaries[count - 1u].pc || registers->waiting ||
        registers->stopped || registers->nmiWanted || registers->irqWanted)
        return NULL;

    unsigned first = 0u;
    unsigned end = count;
    while (first < end) {
        const unsigned middle = first + (end - first) / 2u;
        const FieldBoundary *boundary = &boundaries[middle];
        if (pc < boundary->pc) {
            end = middle;
        } else if (pc > boundary->pc) {
            first = middle + 1u;
        } else {
            const unsigned mode = registers->mf | ((unsigned)registers->xf << 1);
            return opcode == boundary->opcode && (boundary->modes & (1u << mode)) ? boundary : NULL;
        }
    }
    return NULL;
}

static void FetchFieldBoundary(Interp816 *registers, const FieldBoundary *boundary,
    uint32_t pc, bool step_fetches_operand) {
    (void)registers->read(registers->mem, pc);
    g_interp816_cur_pc = pc;
    if (!step_fetches_operand)
        for (unsigned offset = 1u; offset < boundary->length; ++offset)
            (void)registers->read(registers->mem, pc + offset);
}

static int StoreFieldBoundary(Interp816 *registers, Lufia2CpuState *state,
    const Lufia2ExecutionResult *result, uint32_t pc, uint8_t opcode, unsigned cycles) {
    if (opcode == 0xd0u || opcode == 0xf0u || opcode == 0x10u)
        cycles += result->pc != pc + 2u;
    state->direct_page = registers->dp;
    BufferSpanStoreState(registers, state, result->pc, (uint8_t)cycles);
    return (int)cycles;
}

#if defined(LUFIA2_BUILD_FIELD_FRAME_BOUNDARIES)
int Lufia2DecompRunFieldFrameBoundary(
    Interp816 *registers, uint32_t pc, uint8_t opcode) {
    static const FieldBoundary boundaries[] = {
        {0x838000u, 0u, 0xe2u, 2u, 3u, 15u},
        {0x838002u, 0u, 0x4bu, 1u, 3u, 15u},
        {0x838003u, 0u, 0xabu, 1u, 4u, 15u},
        {0x838004u, 0u, 0x20u, 3u, 6u, 15u},
        {0x838007u, 0u, 0xa9u, 2u, 2u, 10u},
        {0x838009u, 0u, 0x8du, 3u, 4u, 10u},
        {0x83800cu, 0u, 0xadu, 3u, 4u, 10u},
        {0x83800fu, 0u, 0xf0u, 2u, 2u, 15u},
        {0x838011u, 0u, 0xa9u, 2u, 2u, 10u},
        {0x838013u, 0u, 0x24u, 2u, 3u, 10u},
        {0x838015u, 0u, 0xd0u, 2u, 2u, 15u},
        {0x838017u, 0u, 0xadu, 3u, 4u, 10u},
        {0x83801au, 0u, 0x89u, 2u, 2u, 10u},
        {0x83801cu, 0u, 0xd0u, 2u, 2u, 15u},
        {0x83801eu, 0u, 0xadu, 3u, 4u, 10u},
        {0x838021u, 0u, 0xd0u, 2u, 2u, 15u},
        {0x838023u, 0u, 0xa9u, 2u, 2u, 10u},
        {0x838025u, 0u, 0x1cu, 3u, 6u, 10u},
        {0x838028u, 0u, 0xf0u, 2u, 2u, 15u},
        {0x83802au, 0u, 0xadu, 3u, 4u, 10u},
        {0x83802du, 0u, 0x89u, 2u, 2u, 10u},
        {0x83802fu, 0u, 0xf0u, 2u, 2u, 15u},
        {0x838031u, 0u, 0x20u, 3u, 6u, 15u},
        {0x838034u, 0u, 0x80u, 2u, 3u, 15u},
        {0x838036u, 0u, 0xa9u, 2u, 2u, 10u},
        {0x838038u, 0u, 0x1cu, 3u, 6u, 10u},
        {0x83803bu, 0u, 0xf0u, 2u, 2u, 15u},
        {0x83803du, 0u, 0xc2u, 2u, 3u, 15u},
        {0x83803fu, 0u, 0xadu, 3u, 4u, 5u},
        {0x838042u, 0u, 0x48u, 1u, 3u, 15u},
        {0x838043u, 0u, 0xadu, 3u, 4u, 5u},
        {0x838046u, 0u, 0x8du, 3u, 4u, 5u},
        {0x838049u, 0u, 0x68u, 1u, 4u, 15u},
        {0x83804au, 0u, 0x8du, 3u, 4u, 5u},
        {0x83804du, 0u, 0xe2u, 2u, 3u, 15u},
        {0x83804fu, 0u, 0x22u, 4u, 8u, 15u},
        {0x838053u, 0u, 0x9cu, 3u, 4u, 10u},
        {0x838056u, 0u, 0x9cu, 3u, 4u, 10u},
        {0x838059u, 0u, 0x9cu, 3u, 4u, 10u},
        {0x83805cu, 0u, 0x9cu, 3u, 4u, 10u},
        {0x83805fu, 0u, 0x4cu, 3u, 3u, 15u},
        {0x838062u, 0u, 0xa9u, 2u, 2u, 10u},
        {0x838064u, 0u, 0x1cu, 3u, 6u, 10u},
        {0x838067u, 0u, 0xf0u, 2u, 2u, 15u},
        {0x838069u, 0u, 0x22u, 4u, 8u, 15u},
        {0x83806du, 0u, 0x82u, 3u, 4u, 15u},
        {0x838070u, 0u, 0x20u, 3u, 6u, 15u},
        {0x838073u, 0u, 0x22u, 4u, 8u, 15u},
        {0x838077u, 0u, 0x20u, 3u, 6u, 15u},
        {0x83807au, 0u, 0x20u, 3u, 6u, 15u},
        {0x83807du, 0u, 0x22u, 4u, 8u, 15u},
        {0x838081u, 0u, 0x20u, 3u, 6u, 15u},
        {0x838084u, 0u, 0x22u, 4u, 8u, 15u},
        {0x838088u, 0u, 0x22u, 4u, 8u, 15u},
        {0x83808cu, 0u, 0x20u, 3u, 6u, 15u},
        {0x83808fu, 0u, 0x20u, 3u, 6u, 15u},
        {0x838092u, 0u, 0xadu, 3u, 4u, 10u},
        {0x838095u, 0u, 0xc9u, 2u, 2u, 10u},
        {0x838097u, 0u, 0xf0u, 2u, 2u, 15u},
        {0x838099u, 0u, 0x22u, 4u, 8u, 15u},
        {0x83809du, 0u, 0xadu, 3u, 4u, 10u},
        {0x8380a0u, 0u, 0x10u, 2u, 2u, 15u},
        {0x8380a2u, 0u, 0x82u, 3u, 4u, 15u},
        {0x8380a5u, 0u, 0xadu, 3u, 4u, 10u},
        {0x8380a8u, 0u, 0xf0u, 2u, 2u, 15u},
        {0x8380aau, 0u, 0x22u, 4u, 8u, 15u},
        {0x8380aeu, 0u, 0xa9u, 2u, 2u, 10u},
        {0x8380b0u, 0u, 0x20u, 3u, 6u, 15u},
        {0x8380b3u, 0u, 0xf0u, 2u, 2u, 15u},
        {0x8380b5u, 0u, 0xafu, 4u, 5u, 10u},
        {0x8380b9u, 0u, 0xd0u, 2u, 2u, 15u},
        {0x8380bbu, 0u, 0x20u, 3u, 6u, 15u},
        {0x8380beu, 0u, 0xd0u, 2u, 2u, 15u},
        {0x8380c0u, 0u, 0xafu, 4u, 5u, 10u},
        {0x8380c4u, 0u, 0xd0u, 2u, 2u, 15u},
        {0x8380c6u, 0u, 0x22u, 4u, 8u, 15u},
        {0x8380cau, 0u, 0x82u, 3u, 4u, 15u},
    };
    const FieldBoundary *boundary = FindFieldBoundary(boundaries,
        sizeof boundaries / sizeof boundaries[0], registers, pc, opcode);
    if (!boundary)
        return 0;

    Lufia2CpuState state = BufferSpanLoadState(registers);
    FieldBoundaryBus bus = {registers, UINT32_MAX, UINT32_MAX, 0u, false};
    if (opcode == 0xadu && !registers->mf) {
        const uint16_t source = pc == 0x83803fu ? 0x05acu : 0x05aeu;
        bus.word_low = ((uint32_t)registers->db << 16) | source;
        bus.word_high = bus.word_low + 1u;
    }
    const Lufia2Memory memory = {
        FieldBoundaryRead, FieldBoundaryWrite, &bus, NULL, NULL};
    FetchFieldBoundary(registers, boundary, pc, false);
    unsigned cycles = boundary->cycles;
    if (opcode == 0x24u)
        cycles += (registers->dp & 0xffu) != 0u;
    if (opcode == 0x48u || opcode == 0x68u || opcode == 0xadu || opcode == 0x8du)
        cycles += !registers->mf;
    const Lufia2ExecutionResult result = Lufia2FieldFrameStep(&memory, &state, pc);
    return StoreFieldBoundary(registers, &state, &result, pc, opcode, cycles);
}
#endif

#if defined(LUFIA2_BUILD_FIELD_ACTOR_BOUNDARIES)
int Lufia2DecompRunFieldActorBoundary(
    Interp816 *registers, uint32_t pc, uint8_t opcode) {
    static const FieldBoundary boundaries[] = {
        {0x83b30du, 0x0000u, 0x9cu, 3u, 4u, 10u},
        {0x83b310u, 0x0000u, 0x7bu, 1u, 2u, 15u},
        {0x83b311u, 0x0000u, 0x8fu, 4u, 5u, 10u},
        {0x83b315u, 0x0000u, 0x8fu, 4u, 5u, 10u},
        {0x83b319u, 0x0000u, 0xa9u, 2u, 2u, 10u},
        {0x83b31bu, 0x0000u, 0x8fu, 4u, 5u, 10u},
        {0x83b31fu, 0x0000u, 0x8fu, 4u, 5u, 10u},
        {0x83b323u, 0x0000u, 0x22u, 4u, 8u, 15u},
        {0x83b327u, 0x0000u, 0xafu, 4u, 5u, 10u},
        {0x83b32bu, 0x0000u, 0x29u, 2u, 2u, 10u},
        {0x83b32du, 0x0000u, 0xc9u, 2u, 2u, 10u},
        {0x83b32fu, 0x0000u, 0xd0u, 2u, 2u, 15u},
        {0x83b331u, 0x0000u, 0xa9u, 2u, 2u, 10u},
        {0x83b333u, 0x0000u, 0x80u, 2u, 3u, 15u},
        {0x83b335u, 0x0000u, 0xc9u, 2u, 2u, 10u},
        {0x83b337u, 0x0000u, 0xd0u, 2u, 2u, 15u},
        {0x83b339u, 0x0000u, 0xa9u, 2u, 2u, 10u},
        {0x83b33bu, 0x0000u, 0x80u, 2u, 3u, 15u},
        {0x83b33du, 0x0000u, 0xc9u, 2u, 2u, 10u},
        {0x83b33fu, 0x0000u, 0xd0u, 2u, 2u, 15u},
        {0x83b341u, 0x0000u, 0xa9u, 2u, 2u, 10u},
        {0x83b343u, 0x0000u, 0x8fu, 4u, 5u, 10u},
        {0x83b347u, 0x0000u, 0x20u, 3u, 6u, 15u},
        {0x83b34au, 0x0000u, 0xc2u, 2u, 3u, 15u},
        {0x83b34cu, 0x0000u, 0xa2u, 3u, 2u, 3u},
        {0x83b34fu, 0x081eu, 0xbdu, 3u, 4u, 10u},
        {0x83b352u, 0x0000u, 0xc9u, 2u, 2u, 10u},
        {0x83b354u, 0x0000u, 0xf0u, 2u, 2u, 15u},
        {0x83b356u, 0x0000u, 0x22u, 4u, 8u, 15u},
        {0x83b35au, 0x085eu, 0xbdu, 3u, 4u, 10u},
        {0x83b35du, 0x0000u, 0xcdu, 3u, 4u, 10u},
        {0x83b360u, 0x0000u, 0xd0u, 2u, 2u, 15u},
        {0x83b362u, 0x0000u, 0xa4u, 2u, 3u, 15u},
        {0x83b364u, 0x08deu, 0xbdu, 3u, 4u, 10u},
        {0x83b367u, 0x05d2u, 0x99u, 3u, 5u, 10u},
        {0x83b36au, 0x081eu, 0xbdu, 3u, 4u, 10u},
        {0x83b36du, 0x0000u, 0x29u, 2u, 2u, 10u},
        {0x83b36fu, 0x081eu, 0x9du, 3u, 5u, 10u},
        {0x83b372u, 0x05fau, 0x99u, 3u, 5u, 10u},
        {0x83b375u, 0x0000u, 0xdau, 1u, 3u, 15u},
        {0x83b376u, 0x089eu, 0xbdu, 3u, 4u, 10u},
        {0x83b379u, 0x0000u, 0xc9u, 2u, 2u, 10u},
        {0x83b37bu, 0x0000u, 0xd0u, 2u, 2u, 15u},
        {0x83b37du, 0x0000u, 0x9cu, 3u, 4u, 10u},
        {0x83b380u, 0x0000u, 0x9cu, 3u, 4u, 10u},
        {0x83b383u, 0x0000u, 0x9cu, 3u, 4u, 10u},
        {0x83b386u, 0x0000u, 0x9cu, 3u, 4u, 10u},
        {0x83b389u, 0x0000u, 0x8du, 3u, 4u, 10u},
        {0x83b38cu, 0x0000u, 0x8du, 3u, 4u, 10u},
        {0x83b38fu, 0x0000u, 0x9cu, 3u, 4u, 10u},
        {0x83b392u, 0x0000u, 0x80u, 2u, 3u, 15u},
        {0x83b394u, 0x0000u, 0x22u, 4u, 8u, 15u},
        {0x83b398u, 0x0000u, 0x22u, 4u, 8u, 15u},
        {0x83b39cu, 0x0000u, 0xfau, 1u, 4u, 15u},
        {0x83b39du, 0x0000u, 0xe6u, 2u, 5u, 10u},
        {0x83b39fu, 0x0000u, 0xcau, 1u, 2u, 15u},
        {0x83b3a0u, 0x0000u, 0x10u, 2u, 2u, 15u},
        {0x83b3a2u, 0x0000u, 0xadu, 3u, 4u, 10u},
        {0x83b3a5u, 0x0000u, 0xcdu, 3u, 4u, 10u},
        {0x83b3a8u, 0x0000u, 0xd0u, 2u, 2u, 15u},
        {0x83b3aau, 0x0000u, 0x22u, 4u, 8u, 15u},
        {0x83b3aeu, 0x0000u, 0xa6u, 2u, 3u, 15u},
        {0x83b3b0u, 0x0000u, 0xa9u, 2u, 2u, 10u},
        {0x83b3b2u, 0x05fau, 0x9du, 3u, 5u, 10u},
        {0x83b3b5u, 0x0000u, 0xadu, 3u, 4u, 10u},
        {0x83b3b8u, 0x05d2u, 0x9du, 3u, 5u, 10u},
        {0x83b3bbu, 0x0000u, 0xadu, 3u, 4u, 10u},
        {0x83b3beu, 0x06bau, 0x9du, 3u, 5u, 10u},
        {0x83b3c1u, 0x0000u, 0xadu, 3u, 4u, 10u},
        {0x83b3c4u, 0x06e2u, 0x9du, 3u, 5u, 10u},
        {0x83b3c7u, 0x0622u, 0xbdu, 3u, 4u, 10u},
        {0x83b3cau, 0x0000u, 0x29u, 2u, 2u, 10u},
        {0x83b3ccu, 0x0622u, 0x9du, 3u, 5u, 10u},
    };
    const FieldBoundary *boundary = FindFieldBoundary(boundaries,
        sizeof boundaries / sizeof boundaries[0], registers, pc, opcode);
    if (!boundary)
        return 0;

    /* The compiled indexed read preserves the extra bus cycle in 16-bit index mode. */
    if (pc == 0x83b376u && !registers->xf)
        return 0;

    Lufia2CpuState state = BufferSpanLoadState(registers);
    FieldBoundaryBus bus = {registers, UINT32_MAX, UINT32_MAX, 0u, false};
    if (opcode == 0xa2u) {
        bus.word_low = pc + 1u;
        bus.word_high = pc + 2u;
    } else if ((opcode == 0xa4u || opcode == 0xa6u) && !registers->xf) {
        bus.word_low = (uint16_t)(registers->dp + 0xa7u);
        bus.word_high = (uint16_t)(bus.word_low + 1u);
    }
    const Lufia2Memory memory = {
        FieldBoundaryRead, FieldBoundaryWrite, &bus, NULL, NULL};
    FetchFieldBoundary(registers, boundary, pc, opcode == 0xa2u);
    unsigned cycles = boundary->cycles;
    if (opcode == 0xa4u || opcode == 0xa6u || opcode == 0xe6u)
        cycles += (registers->dp & 0xffu) != 0u;
    if (opcode == 0xa2u || opcode == 0xa4u || opcode == 0xa6u ||
        opcode == 0xdau || opcode == 0xfau)
        cycles += !registers->xf;
    if (opcode == 0xbdu || opcode == 0x99u || opcode == 0x9du) {
        const uint16_t base = boundary->indexed_base;
        const uint16_t index = opcode == 0x99u ? registers->y : registers->x;
        const bool crossed = ((uint32_t)base >> 8) != ((base + (uint32_t)index) >> 8);
        cycles += crossed || (opcode != 0xbdu && !registers->xf);
    }
    const Lufia2ExecutionResult result = Lufia2FieldActorInstallStep(&memory, &state, pc);
    return StoreFieldBoundary(registers, &state, &result, pc, opcode, cycles);
}
#endif

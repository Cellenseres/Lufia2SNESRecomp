#include "port_routines.h"

#include <stdbool.h>

#include "lufia2_program.h"
#include "native_program.h"
#include "snes/interp_bridge.h"

#if defined(LUFIA2_EXACT_TIMING) && !defined(LUFIA2_HAVE_CPU_REFERENCE)
enum {
    /* Every layer of the map is unpacked, its attributes are not built yet. */
    MAP_UNPACKED = 0x80eb9c,
    MAP_ID = 0x24,
    UPPER_LAYER_CELLS = 0x1d00a,
    UPPER_LAYER_WIDTH = 0x1d012,
    MAP_CELLS = 0x10000,
    TILE = 0x3ff,
};

typedef struct MapCell {
    uint8_t map, x, y;
    uint16_t flags;
    /* Zero keeps the tile. The Japanese tiles have their own numbers. */
    uint16_t tile, japanese_tile;
} MapCell;

typedef struct RomByte {
    uint32_t offset;
    uint8_t before, after;
} RomByte;

/* Fields the European releases corrected. The German one came last and has
 * the most: which side of a wall hides the party and where it can walk. */
static const MapCell kMapCells[] = {
    {171, 12, 12, 0x4000, 0x08f, 0x115},
    {175, 5, 7, 0xc000, 0x122, 0x122},
    {175, 5, 8, 0xc000, 0x122, 0x122},
    {175, 5, 9, 0xc000, 0x122, 0x122},
    {212, 43, 15, 0xd400, 0, 0},
    {212, 44, 15, 0xd400, 0, 0},
    {219, 53, 50, 0x0800, 0, 0},
    {219, 54, 50, 0x0c00, 0, 0},
    {232, 25, 29, 0xc000, 0, 0},
    {232, 26, 29, 0x0c00, 0, 0},
    {232, 25, 30, 0x0c00, 0, 0},
    {236, 38, 16, 0x0c00, 0, 0},
    {236, 39, 72, 0x0c00, 0, 0},
    {236, 39, 73, 0x0800, 0, 0},
    {236, 39, 74, 0x0800, 0, 0},
    {236, 39, 75, 0x0800, 0, 0},
    {236, 39, 76, 0x0800, 0, 0},
};

/* The later releases have these values. */
static const RomByte kJapaneseBytes[] = {
    /* A returning Dragon egg could hide in the chest of the Magic bikini. */
    {0x9bb70, 0x00, 0x20},
    /* Two scenes played without the talk in Narvick that leads to them. */
    {0x6529d, 0x66, 0x68},
    {0x65512, 0x69, 0x6b},
};

extern uint8_t g_ram[0x20000];

static uint8_t *RamWord(uint32_t usa) {
    return g_ram + Lufia2RamAddress(usa);
}

static uint16_t ReadWord(const uint8_t *at) {
    return (uint16_t)(at[0] | at[1] << 8);
}

static void CorrectMapCells(CpuState *cpu, uint32_t pc) {
    (void)pc;
    const uint8_t map = g_ram[(uint16_t)(cpu->D + MAP_ID)];
    const uint16_t cells = ReadWord(RamWord(UPPER_LAYER_CELLS));
    const uint16_t width = ReadWord(RamWord(UPPER_LAYER_WIDTH));
    for (size_t i = 0; i < sizeof(kMapCells) / sizeof(kMapCells[0]); ++i) {
        const MapCell *cell = &kMapCells[i];
        if (cell->map != map)
            continue;
        uint8_t *at = g_ram + MAP_CELLS + (uint16_t)(cells + 2 * (cell->y * width + cell->x));
        uint16_t tile = Lufia2ProgramIsJapanese() ? cell->japanese_tile : cell->tile;
        if (!tile)
            tile = ReadWord(at) & TILE;
        at[0] = (uint8_t)tile;
        at[1] = (uint8_t)((cell->flags | tile) >> 8);
    }
}

static bool EnterRoutineAt(const NativeCall *routines, size_t count, uint32_t pc) {
    for (size_t i = 0; i < count; ++i)
        if (routines[i].site == pc) {
            interp_bridge_pre_opcode_redirect(routines[i].target);
            return true;
        }
    return false;
}

static void EnterPortRoutine(CpuState *cpu, uint32_t pc) {
    (void)cpu;
    const NativeProgram *program = lufia2_native_program;
    pc |= 0x800000u;
    if (!EnterRoutineAt(program->port_routines, program->port_routine_count, pc))
        EnterRoutineAt(program->frue_routines, program->frue_routine_count, pc);
}

void Lufia2FrueRoutinesInstall(bool version81) {
    const NativeProgram *program = lufia2_native_program;
    const size_t count = version81 ? program->frue81_routine_count : program->frue_routine_count;
    for (size_t i = 0; i < count; ++i)
        interp_bridge_set_pre_opcode_hook(program->frue_routines[i].site, EnterPortRoutine);
}

void Lufia2PortRoutinesInstall(uint8_t *rom, size_t size) {
    const NativeProgram *program = lufia2_native_program;
    for (size_t i = 0; i < program->port_routine_count; ++i)
        interp_bridge_set_pre_opcode_hook(program->port_routines[i].site, EnterPortRoutine);
    interp_bridge_set_pre_opcode_hook(Lufia2CodeAddress(MAP_UNPACKED), CorrectMapCells);
    if (!Lufia2ProgramIsJapanese())
        return;
    for (size_t i = 0; i < sizeof(kJapaneseBytes) / sizeof(kJapaneseBytes[0]); ++i) {
        const RomByte *byte = &kJapaneseBytes[i];
        if (byte->offset < size && rom[byte->offset] == byte->before)
            rom[byte->offset] = byte->after;
    }
}
#endif

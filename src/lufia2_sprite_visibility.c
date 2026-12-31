#include "lufia2_sprite_visibility.h"
#include "lufia2_map_visibility.h"
#include "lufia2_program.h"
#include "widescreen.h"

#if defined(LUFIA2_EXACT_TIMING)
#include "cpu_state.h"
#include "decomp_bridge/cpu_state_adapter.h"
#include "snes/interp_bridge.h"
#endif

enum {
    ACTOR_CULL_PADDING = 64,
    FIELD_OAM_CAPACITY = 128,
    /* OAM X wraps at 512; past this reach a figure returns at the other edge. */
    ACTOR_WRAP_REACH = 224,
};

static uint8_t AcceptWorldPoint(void *context, uint16_t x, uint16_t y) {
    (void)context;
    return Lufia2MapWidescreenWorldPointIsVisible(x, y);
}

Lufia2ExecutionResult Lufia2PatchedFieldActorSprites(
    const Lufia2Memory *memory, Lufia2CpuState *cpu) {
    Lufia2FieldActorVisibility visibility = {0};

    if (!g_ws_active || !Lufia2MapWidescreenIsActive())
        return Lufia2FieldActorSprites(memory, cpu);
    /* Actor anchors are not sprite bounds; keep whole figures past the edge. */
    visibility.horizontal_padding = (uint16_t)(g_ws_extra + ACTOR_CULL_PADDING);
    if (visibility.horizontal_padding > ACTOR_WRAP_REACH - g_ws_extra)
        visibility.horizontal_padding = (uint16_t)(ACTOR_WRAP_REACH - g_ws_extra);
    visibility.vertical_padding = ACTOR_CULL_PADDING;
    visibility.oam_capacity = FIELD_OAM_CAPACITY;
    visibility.accept = AcceptWorldPoint;
    return Lufia2FieldActorSpritesWithVisibility(memory, cpu, &visibility);
}

#if defined(LUFIA2_EXACT_TIMING)
enum {
    /* The actor loop is done; the sprite count and upload flag are not set. */
    ACTOR_SPRITES_FINISH = 0x83a473,
    LAST_ACTOR_ENTRY = 0x1d0b0,
    DP_NEXT_ENTRY = 0x5f,
    DP_ACTOR_COUNT = 0x60,
    FIRST_ACTOR_ENTRY = 16,
    MULTIPLICAND = 0x4202,
    MULTIPLIER = 0x4203,
    PRODUCT_LOW = 0x4216,
    PRODUCT_HIGH = 0x4217,
};

extern uint8_t g_ram[0x20000];
extern const uint8_t *g_rom;

typedef struct Multiplication {
    uint8_t factor;
    uint16_t product;
} Multiplication;

static uint8_t *WorkRam(uint32_t address) {
    const uint32_t bank = address >> 16;
    if (bank == 0x7eu || bank == 0x7fu)
        return &g_ram[Lufia2RamAddress(address & 0x1ffffu)];
    return (bank & 0x40u) == 0 && (address & 0xffffu) < 0x2000u ?
        &g_ram[Lufia2RamAddress(address & 0x1fffu)] : NULL;
}

static uint8_t ReadUntimed(void *context, uint32_t address) {
    const Multiplication *math = context;
    const uint8_t *ram = WorkRam(address);
    if (ram)
        return *ram;
    if (address & 0x8000u)
        return g_rom[(address >> 1 & 0x3f8000u) | (address & 0x7fffu)];
    switch (address & 0xffffu) {
    case PRODUCT_LOW: return (uint8_t)math->product;
    case PRODUCT_HIGH: return (uint8_t)(math->product >> 8);
    default: return 0;
    }
}

static void WriteUntimed(void *context, uint32_t address, uint8_t value) {
    Multiplication *math = context;
    uint8_t *ram = WorkRam(address);
    if (ram)
        *ram = value;
    else if ((address & 0xffffu) == MULTIPLICAND)
        math->factor = value;
    else if ((address & 0xffffu) == MULTIPLIER)
        math->product = (uint16_t)(math->factor * value);
}

/* The original code has built its 4:3 list and spent its time. Build the wide
 * list over it, before the frame's sprites are released for upload. */
static void WidenActorSprites(CpuState *cpu, uint32_t pc24) {
    Multiplication math = {0};
    const Lufia2Memory memory = {ReadUntimed, WriteUntimed, &math, NULL, NULL};
    Lufia2CpuState state;

    (void)pc24;
    if (!g_ws_active || !Lufia2MapWidescreenIsActive())
        return;
    if (g_ram[(uint16_t)(cpu->D + DP_ACTOR_COUNT)] != 0)
        g_ram[LAST_ACTOR_ENTRY] = (uint8_t)(
            g_ram[(uint16_t)(cpu->D + DP_NEXT_ENTRY)] - FIRST_ACTOR_ENTRY - 1);
    Lufia2BridgeLoadCpuState(cpu, &state);
    state.accumulator_is_8_bit = 1;
    state.index_is_8_bit = 1;
    (void)Lufia2PatchedFieldActorSprites(&memory, &state);
}
#endif

void Lufia2SpriteVisibilityInstall(void) {
#if defined(LUFIA2_EXACT_TIMING)
    interp_bridge_set_pre_opcode_hook(Lufia2CodeAddress(ACTOR_SPRITES_FINISH), WidenActorSprites);
#endif
}

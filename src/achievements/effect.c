#include "effect.h"
#include "lufia2_spc_image.h"

#include "lufia2/spc_driver.h"
#include "snesrecomp_platform/snes_dsp_core.h"

#include <stdlib.h>
#include <string.h>

enum {
    DRIVER_OFFSET = 0x84000, JAPANESE_DRIVER_OFFSET = 0x7C000,
    SAMPLE_TABLE = 0xC0000, SAMPLE_BASE = 0x5800,
    DIRECTORY = 0x0200, INSTRUMENTS = 0x08D2,
    SHOP_CONFIRM = 0x7B, PLAY_EFFECT = 4,
    FRAMES_PER_TICK = 125 * 128 / 32
};

typedef struct {
    uint8_t ram[65536];
    SrSnesDspCore dsp;
    uint8_t ports[4];
    bool tick;
    unsigned frames;
    int16_t *mono;
} EffectPlayer;

static unsigned Word(const uint8_t *p) {
    return p[0] | (p[1] << 8);
}

static void StoreWord(uint8_t *p, unsigned value) {
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

static bool LoadDriver(uint8_t *ram, const uint8_t *image, size_t size, size_t offset) {
    if (size < offset + 8 + LUFIA2_SPC_CODE_SIZE + LUFIA2_SPC_DATA_SIZE)
        return false;
    const uint8_t *code = image + offset;
    const uint8_t *data = code + 4 + LUFIA2_SPC_CODE_SIZE;
    if (Word(code) != LUFIA2_SPC_CODE_SIZE || Word(code + 2) != LUFIA2_SPC_CODE_START ||
        Word(data) != LUFIA2_SPC_DATA_SIZE || Word(data + 2) != LUFIA2_SPC_DATA_START)
        return false;
    memcpy(ram + LUFIA2_SPC_CODE_START, code + 4, LUFIA2_SPC_CODE_SIZE);
    memcpy(ram + LUFIA2_SPC_DATA_START, data + 4, LUFIA2_SPC_DATA_SIZE);
    return Lufia2SpcImageSupported(ram);
}

/* The game uploads 32 fixed samples before any song. Each table offset
 * points to a length, loop offset, instrument settings and BRR data. */
static bool LoadSamples(uint8_t *ram, const uint8_t *image, size_t size) {
    unsigned cursor = SAMPLE_BASE;
    if (size < SAMPLE_TABLE + 32 * 3)
        return false;
    for (unsigned i = 0; i < 32; ++i) {
        const uint8_t *entry = image + SAMPLE_TABLE + 3 * i;
        const size_t offset = SAMPLE_TABLE + Word(entry) + (entry[2] << 16);
        if (offset + 8 > size)
            return false;
        const uint8_t *sample = image + offset;
        const unsigned length = Word(sample);
        if (offset + 8 + length > size || cursor + length > 65536)
            return false;
        StoreWord(ram + DIRECTORY + 4 * i, cursor);
        StoreWord(ram + DIRECTORY + 4 * i + 2, cursor + Word(sample + 2));
        memcpy(ram + INSTRUMENTS + 4 * i, sample + 4, 4);
        memcpy(ram + cursor, sample + 8, length);
        cursor += length;
    }
    return true;
}

static uint16_t ReadRam(void *context, uint16_t address) {
    return ((EffectPlayer *)context)->ram[address];
}

static void WriteRam(void *context, uint16_t address, uint16_t value) {
    ((EffectPlayer *)context)->ram[address] = (uint8_t)value;
}

static uint8_t ReadPort(void *context, unsigned port) {
    return ((EffectPlayer *)context)->ports[port];
}

static uint8_t ReadDsp(void *context, uint8_t reg) {
    return (uint8_t)sr_snes_dsp_core_read(&((EffectPlayer *)context)->dsp, reg);
}

static void WriteDsp(void *context, uint8_t reg, uint8_t value) {
    sr_snes_dsp_core_write(&((EffectPlayer *)context)->dsp, reg, value);
}

static void RenderUntil(EffectPlayer *player, unsigned end) {
    while (player->frames < end && player->frames < LUFIA2_EFFECT_FRAMES) {
        int16_t stereo[2];
        sr_snes_dsp_core_cycle(&player->dsp, stereo);
        player->mono[player->frames++] = (int16_t)((stereo[0] + stereo[1]) / 2);
    }
}

static void Delay(void *context, unsigned cycles) {
    EffectPlayer *player = context;
    RenderUntil(player, player->frames + cycles / 32);
}

static uint8_t ReadTimer(void *context, unsigned timer) {
    EffectPlayer *player = context;
    if (timer == 0)
        return 1; /* Skip the startup wait. No song is running. */
    const bool due = player->tick;
    player->tick = false;
    return due;
}

static void IgnoreOutput(void *context, unsigned port, uint8_t value) {
    (void)context;
    (void)port;
    (void)value;
}

static void IgnoreControl(void *context, uint8_t value) {
    (void)context;
    (void)value;
}

static bool Command(EffectPlayer *player, Lufia2SpcDriver *driver, uint8_t low, uint8_t high) {
    player->ports[2] = low;
    player->ports[3] = high;
    Lufia2SpcDriverRun(driver);
    if (driver->wait != LUFIA2_SPC_WAIT_ACKNOWLEDGE)
        return false;
    player->ports[2] = player->ports[3] = 0;
    Lufia2SpcDriverRun(driver);
    return driver->wait == LUFIA2_SPC_WAIT_IDLE;
}

static bool Play(EffectPlayer *player) {
    const SrSnesDspMemory memory = {player, ReadRam, WriteRam};
    sr_snes_dsp_core_init(&player->dsp, &memory);
    const Lufia2SpcHardware hardware = {
        player, ReadPort, IgnoreOutput, ReadDsp, WriteDsp, Delay,
        IgnoreControl, IgnoreOutput, ReadTimer
    };
    Lufia2SpcDriver driver;
    Lufia2SpcDriverStart(&driver, player->ram, &hardware);
    if (!Command(player, &driver, 0x67, 0x89))
        return false;
    player->frames = 0;
    player->ports[0] = SHOP_CONFIRM;
    if (!Command(player, &driver, PLAY_EFFECT, PLAY_EFFECT))
        return false;
    for (unsigned end = FRAMES_PER_TICK; player->frames < LUFIA2_EFFECT_FRAMES;
         end += FRAMES_PER_TICK) {
        player->tick = true;
        Lufia2SpcDriverRun(&driver);
        RenderUntil(player, end);
    }
    return true;
}

bool Lufia2RenderUnlockEffect(const uint8_t *image, size_t size, int16_t *mono) {
    EffectPlayer *player = calloc(1, sizeof(*player));
    if (!player)
        return false;
    player->mono = mono;
    const bool ok = image &&
        (LoadDriver(player->ram, image, size, DRIVER_OFFSET) ||
         LoadDriver(player->ram, image, size, JAPANESE_DRIVER_OFFSET)) &&
        LoadSamples(player->ram, image, size) && Play(player);
    free(player);
    return ok;
}

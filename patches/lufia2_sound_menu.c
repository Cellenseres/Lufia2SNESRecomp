#include "lufia2_sound_menu.h"

#include "cpu_state.h"
#include "decomp_bridge/host_events.h"
#include "snes/interp_bridge.h"

enum {
    DISPATCH_TARGET_STORE = 0x82803d,
    CONFIG_LEFT_TABLE_RETURN = 0xbf51,
    MUSIC_TABLE_OFFSET = 7,
    WRONG_MUSIC_TARGET = 0xb3ad,
    MUSIC_TARGET = 0xbfad,
    TABLE_POINTER = 0x5d,
    TABLE_BANK = 0x5f,
};

static bool s_fix_enabled = true;
static bool s_supported_rom;

bool Lufia2SoundMenuFixEnabled(void) {
    return s_fix_enabled;
}

void Lufia2SoundMenuSetFixEnabled(bool enabled) {
    s_fix_enabled = enabled;
}

void Lufia2SoundMenuCorrectTarget(CpuState *cpu, uint32_t pc24) {
    if (!s_fix_enabled || !s_supported_rom || !cpu->ram ||
        (pc24 & 0x7fffffu) != (DISPATCH_TARGET_STORE & 0x7fffffu) ||
        (cpu->PB & 0x7fu) != 2u || cpu->emulation ||
        cpu->m_flag || cpu->x_flag || cpu->D != 0u ||
        cpu->Y != MUSIC_TABLE_OFFSET || cpu->A != WRONG_MUSIC_TARGET ||
        cpu->ram[TABLE_POINTER] != (CONFIG_LEFT_TABLE_RETURN & 0xffu) ||
        cpu->ram[TABLE_POINTER + 1u] != (CONFIG_LEFT_TABLE_RETURN >> 8) ||
        cpu->ram[TABLE_BANK] != cpu->PB)
        return;

    /* Both targets have identical N/Z flags. */
    cpu->A = MUSIC_TARGET;
}

bool Lufia2SoundMenuInstall(const uint8_t *rom, size_t size) {
    /* The loader has already matched the ROM by its hash. */
    s_supported_rom = rom && size >= 2621440u;
    Lufia2DecompSetMenuDispatchEvent(Lufia2SoundMenuCorrectTarget);
    if (s_supported_rom)
        interp_bridge_set_pre_opcode_hook(DISPATCH_TARGET_STORE, Lufia2SoundMenuCorrectTarget);
    return s_supported_rom;
}

#include "lufia2_battle.h"
#include "lufia2_program.h"

Lufia2BattleState Lufia2BattleInspect(const uint8_t *wram) {
    Lufia2BattleState state = {LUFIA2_NMI_UNKNOWN, false, false, 0, false};
    if (!wram)
        return state;
    /* $80:80E4-$80:80EC builds JSL target; RTS at $67-$6B.
     * $80:864C only calls it while $6A (target bank) is nonzero.
     * Installers clear that bank before replacing the target. Validate the
     * whole stub so a disabled, torn or unknown callback cannot claim Battle. */
    const uint8_t *stub = wram + LUFIA2_WRAM_SCENE_NMI;
    if (stub[0] == 0x22u && stub[4] == 0x60u) {
        const uint32_t target = stub[1] | ((uint32_t)stub[2] << 8) |
                                ((uint32_t)stub[3] << 16);
        static const struct {
            uint32_t callback;
            Lufia2NmiScene scene;
        } scenes[] = {
            {0x839fa9u, LUFIA2_NMI_FIELD}, {0x858dc5u, LUFIA2_NMI_BATTLE},
            {0x86cef6u, LUFIA2_NMI_WORLD_MAP}, {0x82939cu, LUFIA2_NMI_MENU},
            {0x8092a4u, LUFIA2_NMI_INTRO},
        };
        for (unsigned i = 0; i < sizeof scenes / sizeof scenes[0]; i++)
            if (Lufia2CodeAddress(scenes[i].callback) == target)
                state.nmi_scene = scenes[i].scene;
    }
    state.active = state.nmi_scene == LUFIA2_NMI_BATTLE;
    /* $81:81EE copies the encounter background; $81:B9C8 indexes its
     * resource table. This byte is reused in other scenes, not a scene flag. */
    state.background_id = wram[Lufia2RamAddress(LUFIA2_WRAM_BATTLE_BACKGROUND_ID)];
    state.background_valid =
        state.background_id >= LUFIA2_BATTLE_BACKGROUND_MIN &&
        state.background_id <= LUFIA2_BATTLE_BACKGROUND_MAX;
    /* Setup blanks this shadow before publishing the Battle callback. The
     * live PPU can still carry the outgoing picture until the next NMI. */
    const uint8_t display = wram[LUFIA2_WRAM_DISPLAY_SHADOW];
    state.display_ready = !(display & 0x80u) && (display & 0x0fu) != 0u;
    return state;
}

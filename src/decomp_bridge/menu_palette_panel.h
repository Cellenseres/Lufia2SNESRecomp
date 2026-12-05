#ifndef LUFIA2_MENU_PALETTE_PANEL_H
#define LUFIA2_MENU_PALETTE_PANEL_H

#include "direct_continuation_runtime.h"

typedef bool (*MenuPaletteHookOwned)(uint32_t, InterpPreOpcodeHook);
typedef bool (*MenuPaletteResume)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);

typedef struct MenuDisplayFadeHost {
    MenuPaletteHookOwned owns_fade_hook;
    MenuPaletteResume resume_wait;
    MenuPaletteResume resume_sprite_frame;
} MenuDisplayFadeHost;

typedef struct MenuPalettePanelHost {
    bool (*boundary_ready_with_hook)(const CpuState *, uint32_t, unsigned, long, long, MenuPaletteHookOwned);
    void (*correct_sound_target)(CpuState *, uint32_t);
    MenuPaletteHookOwned owns_panel;
    MenuPaletteHookOwned owns_sound;
    MenuPaletteHookOwned owns_save_wait;
    MenuPaletteHookOwned owns_world_wait;
    MenuPaletteHookOwned owns_window_number;
    MenuPaletteResume resume_sprite_frame;
    MenuPaletteResume resume_wait;
    MenuPaletteResume frame_return;
    MenuPaletteResume resume_input;
    MenuPaletteResume redraw;
    MenuPaletteResume resume_slide;
    DirectAccountedSpan cursor_span;
} MenuPalettePanelHost;

int Lufia2RunMenuDisplayFadeBoundary(Interp816 *registers, uint32_t site, uint8_t opcode);
bool Lufia2ResumeMenuDisplayFade(const MenuDisplayFadeHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2MenuWindowCounterCaller(const CpuState *cpu, uint16_t stack);
int Lufia2RunMenuPalettePanelSpan(Interp816 *registers, CpuState *cpu, uint32_t site,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, unsigned room, long *steps);
bool Lufia2ResumeMenuPalettePanel(const MenuPalettePanelHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

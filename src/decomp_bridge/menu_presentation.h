#ifndef LUFIA2_MENU_PRESENTATION_H
#define LUFIA2_MENU_PRESENTATION_H

#include "direct_continuation_runtime.h"

typedef bool (*MenuPresentationResume)(CpuState *, uint32_t *, long *, long, uint64_t *, uint64_t *, int *);
typedef bool (*MenuPresentationOwnsHook)(uint32_t, InterpPreOpcodeHook);

typedef struct MenuPresentationHost {
    bool (*boundary_ready_with_hook)(const CpuState *, uint32_t, unsigned, long, long, MenuPresentationOwnsHook);
    MenuPresentationResume resume_wait;
    MenuPresentationResume resume_sprite_frame;
    MenuPresentationResume resume_input;
    MenuPresentationResume redraw;
    MenuPresentationResume reset_buttons;
    int (*run_fade_boundary)(Interp816 *, uint32_t, uint8_t);
    DirectAccountedSpan run_palette_panel;
    DirectAccountedSpan poll_sprite_motion;
    MenuPresentationOwnsHook owns_fade_hook;
    MenuPresentationOwnsHook owns_sound_hook;
    MenuPresentationOwnsHook owns_rectangle_hook;
    MenuPresentationOwnsHook owns_select_hook;
    MenuPresentationOwnsHook owns_window_number_hook;
} MenuPresentationHost;

bool Lufia2ResumeMenuPaletteFade(const MenuPresentationHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeMenuPaletteCursor(const MenuPresentationHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeEquipmentSlide(const MenuPresentationHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeMenuMosaic(const MenuPresentationHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeMenuSpriteMotion(const MenuPresentationHost *host, CpuState *cpu, uint32_t *pc,
    long *steps, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

#ifndef LUFIA2_MENU_PANEL_SLIDE_H
#define LUFIA2_MENU_PANEL_SLIDE_H

#include "direct_continuation_runtime.h"

typedef bool (*MenuSlideChild)(CpuState *, uint32_t *, long *, long,
    uint64_t *, uint64_t *, int *);

typedef struct MenuHorizontalSlideHost {
    DirectAccountedSpan shop_span;
    DirectAccountedSpan panel_span;
    MenuSlideChild resume_sprite_frame;
    MenuSlideChild resume_shop_wait;
} MenuHorizontalSlideHost;

bool Lufia2PanelVerticalSlideCaller(const CpuState *cpu, uint16_t stack);
bool Lufia2PanelHorizontalSlideCaller(const CpuState *cpu, uint16_t stack);
bool Lufia2ResumeVerticalMenuSlide(DirectAccountedSpan span, MenuSlideChild resume_sprite_frame,
    MenuSlideChild resume_frame_wait,
    CpuState *cpu, uint32_t *pc, long *steps, long cap, uint64_t *write_epoch,
    uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeHorizontalMenuSlide(const MenuHorizontalSlideHost *host,
    CpuState *cpu, uint32_t *pc, long *steps, long cap, uint64_t *write_epoch,
    uint64_t *dynamic_epoch, int *result);

#endif

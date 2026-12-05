#include "lufia2_menu_sprite_window.h"

#include "lufia2_ui_layout_internal.h"

#include <string.h>

void Lufia2MenuMaskSpriteRow(uint32_t *pixels, bool screen_enabled,
    const int16_t *edges, unsigned spans, unsigned mask) {
    if (!screen_enabled) {
        memset(pixels, 0, LUFIA2_UI_NATIVE_WIDTH * sizeof *pixels);
        return;
    }
    for (unsigned span = 0; span < spans; ++span) {
        if (!(mask & (1u << span)))
            continue;
        const int left = edges[span] > 0 ? edges[span] : 0;
        const int right = edges[span + 1] < LUFIA2_UI_NATIVE_WIDTH
            ? edges[span + 1] : LUFIA2_UI_NATIVE_WIDTH;
        if (left < right)
            memset(pixels + left, 0, (unsigned)(right - left) * sizeof *pixels);
    }
}

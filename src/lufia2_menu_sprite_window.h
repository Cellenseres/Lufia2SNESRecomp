#ifndef LUFIA2_MENU_SPRITE_WINDOW_H
#define LUFIA2_MENU_SPRITE_WINDOW_H

#include <stdbool.h>
#include <stdint.h>

void Lufia2MenuMaskSpriteRow(uint32_t *pixels, bool screen_enabled,
    const int16_t *edges, unsigned spans, unsigned mask);

#endif

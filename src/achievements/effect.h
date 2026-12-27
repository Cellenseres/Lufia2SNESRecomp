#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { LUFIA2_EFFECT_RATE = 32040, LUFIA2_EFFECT_FRAMES = 24000 };

/* Run a private sound driver once so the notification cannot steal a game voice. */
bool Lufia2RenderUnlockEffect(const uint8_t *image, size_t size, int16_t *mono);

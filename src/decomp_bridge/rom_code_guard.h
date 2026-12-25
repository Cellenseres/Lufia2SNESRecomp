#ifndef LUFIA2_ROM_CODE_GUARD_H
#define LUFIA2_ROM_CODE_GUARD_H

#include <string.h>

#include "snes/cart.h"

/* The loader accepts a single ROM by its hash, so the original code cannot
 * differ while the game runs. LUFIA2_VERIFY_ROM_CODE keeps the comparisons
 * to catch a native block that is tied to the wrong address. */
static inline bool Lufia2CodeDiffers(const Cart *cart, unsigned offset, const void *expected, size_t size) {
#if defined(LUFIA2_VERIFY_ROM_CODE)
    return memcmp(cart->rom + offset, expected, size) != 0;
#else
    (void)cart;
    (void)offset;
    (void)expected;
    (void)size;
    return false;
#endif
}

static inline bool Lufia2CodeByteDiffers(const Cart *cart, unsigned offset, unsigned expected) {
#if defined(LUFIA2_VERIFY_ROM_CODE)
    return cart->rom[offset] != expected;
#else
    (void)cart;
    (void)offset;
    (void)expected;
    return false;
#endif
}

#endif

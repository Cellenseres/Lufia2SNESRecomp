#ifndef LUFIA2_MENU_WINDOW_PATTERNS_H
#define LUFIA2_MENU_WINDOW_PATTERNS_H

#include "native_span_bus.h"

static inline bool Lufia2DecompIsWindowPatternByte(const Cart *cart, uint32_t address) {
    return Lufia2DecompIsWramByte(address) ||
        Lufia2DecompIsLoRomDataByte(cart, address | 0x800000u);
}


#endif

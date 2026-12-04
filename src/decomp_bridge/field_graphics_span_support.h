#ifndef LUFIA2_FIELD_GRAPHICS_SPAN_SUPPORT_H
#define LUFIA2_FIELD_GRAPHICS_SPAN_SUPPORT_H

#include "native_span_bus.h"

static inline bool FieldMetatileReadableWord(const Cart *cart, uint32_t address) {
    const uint32_t next = (address + 1u) & 0xffffffu;
    return (Lufia2DecompIsWramByte(address) || Lufia2DecompIsLoRomDataByte(cart, address)) &&
        (Lufia2DecompIsWramByte(next) || Lufia2DecompIsLoRomDataByte(cart, next));
}


static inline bool Lufia2DecompIsFieldDisplayWriteByte(uint32_t address, bool dma) {
    if (Lufia2DecompIsWramByte(address))
        return true;
    if (((address >> 16) & 0x7fu) >= 0x40u)
        return false;
    const uint16_t port = (uint16_t)address;
    return (port >= 0x2100u && port <= 0x2133u) || port == 0x420cu ||
           (dma && (port == 0x420bu || (port >= 0x4300u && port <= 0x430fu)));
}


#endif

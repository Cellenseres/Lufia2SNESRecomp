#ifndef LUFIA2_PPU_SHADOW_H
#define LUFIA2_PPU_SHADOW_H

#include <stdbool.h>
#include <stdint.h>

struct Ppu;
typedef struct Lufia2PpuShadowSpans {
    int16_t edges[8];
    uint8_t count, masked;
} Lufia2PpuShadowSpans;

void Lufia2PpuReadShadowSpans(struct Ppu *ppu, unsigned layer, unsigned line, bool sub,
    Lufia2PpuShadowSpans *spans);

#endif

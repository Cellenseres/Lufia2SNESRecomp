#ifndef LUFIA2_GRAY_PALETTE_TIMING_H
#define LUFIA2_GRAY_PALETTE_TIMING_H

#include "cpu_state.h"

typedef enum Lufia2GrayPaletteOutput {
    LUFIA2_GRAY_PALETTE_WRITE_BUFFER,
    LUFIA2_GRAY_PALETTE_TO_BUFFER,
    LUFIA2_GRAY_PALETTE_SOURCE,
    LUFIA2_GRAY_PALETTE_OUTPUT_COUNT
} Lufia2GrayPaletteOutput;

bool Lufia2TryTimedGrayPalette(CpuState *cpu, Lufia2GrayPaletteOutput output,
    RecompReturn *returned);

#endif

#ifndef LUFIA2_DISSOLVE_SPAN_CLOCK_H
#define LUFIA2_DISSOLVE_SPAN_CLOCK_H

#include "fixed_span_clock.h"

static inline uint8_t ReadDissolveCrossedPage(FixedSpanClock *span,
    uint32_t address) {
    const FixedSpanOpcode *timing = span->timing;
    const unsigned index = span->index;
    const unsigned progress_mask = span->progress_mask;
    FixedSpanOpcode adjusted = timing[index];
    ++adjusted.cycles;
    span->timing = &adjusted;
    span->index = span->progress_mask = 0u;
    const uint8_t value = FixedSpanRead(span, address);
    const bool progress = (span->progress_mask & 1u) != 0u;
    span->timing = timing;
    span->index = index + 1u;
    span->progress_mask = progress_mask |
        (progress && index < 32u ? 1u << index : 0u);
    return value;
}

#endif

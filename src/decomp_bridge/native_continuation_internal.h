#ifndef LUFIA2_NATIVE_CONTINUATION_INTERNAL_H
#define LUFIA2_NATIVE_CONTINUATION_INTERNAL_H

#include <stddef.h>

#include "native_continuation.h"
#include "native_span_clock.h"

typedef struct ContinuationRange ContinuationRange;

typedef struct Continuation {
    NativeSpanState span;
    Interp816 *registers;
    CpuState *cpu;
    const Cart *cart;
    uint32_t bank;
    uint64_t dynamic_epoch;
    uint64_t write_epoch;
    bool batched;
    bool caller_accounts;
} Continuation;

struct ContinuationRange {
    uint32_t first;
    uint32_t last;
    void (*run)(Continuation *, uint16_t);
};

extern const uint64_t *const lufia2_continuation_hook_pages;

#endif

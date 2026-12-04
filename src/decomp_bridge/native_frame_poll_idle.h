#ifndef LUFIA2_NATIVE_FRAME_POLL_IDLE_H
#define LUFIA2_NATIVE_FRAME_POLL_IDLE_H

#include <stdint.h>
#include "cpu_state.h"
#include "snes/snes.h"

typedef struct FramePollIdleRuntime {
    const unsigned *opcode_budget;
    uint64_t *continuous_read_epoch;
    const uint64_t *apu_pending_master;
    uint64_t (*apu_flush_threshold)(void);
    const uint8_t *(*recorded_value)(uint32_t address, uint8_t expected);
} FramePollIdleRuntime;

extern const FramePollIdleRuntime lufia2_frame_poll_idle_runtime;

/* At most 1024 opcode slots, with at most 46 master clocks per pair.
 * Reject an out-of-span 64-bit distance before narrowing its division. */
static inline unsigned Lufia2DecompFramePollEdgeChunk(uint64_t need,
    uint32_t pair_master, uint32_t first_master, unsigned chunk) {
    const uint32_t limit = (chunk / 2u + 1u) * pair_master;
    if (need > limit) return chunk;
    const uint32_t pairs = need ? ((uint32_t)need - 1u) / pair_master : 0u;
    const uint32_t tail = (uint32_t)need - pairs * pair_master;
    const unsigned boundary = pairs * 2u + (tail <= first_master ? 1u : 2u);
    return boundary < chunk ? boundary : chunk;
}

static inline bool FramePollChannelsIdle(const Snes *snes) {
    const Dma *dma = snes->dma;
    if (!snes->hdmaBeamOff && dma->hdmaPendingInit)
        return false;
    for (unsigned index = 0u; index < 8u; ++index) {
        const DmaChannel *channel = dma->channel + index;
        if (channel->dmaActive || (!snes->hdmaBeamOff && channel->hdmaActive))
            return false;
    }
    return true;
}

#endif

#include "frame_return_host.h"
#include "frame_returns.h"

extern uint64_t g_interp_bridge_write_epoch;

static unsigned s_frame_return_opcodes;
static unsigned s_frame_return_progress_mask;
static unsigned s_frame_return_last_progress;

void Lufia2DecompFrameReturnComplete(unsigned count, unsigned progress_mask) {
    s_frame_return_opcodes = count;
    s_frame_return_progress_mask = progress_mask;
    s_frame_return_last_progress = 0u;
}

void Lufia2DecompFrameReturnCompleteSpan(unsigned count, unsigned last_progress) {
    s_frame_return_opcodes = count;
    s_frame_return_progress_mask = 0u;
    s_frame_return_last_progress = last_progress;
}

void Lufia2DecompFrameReturnContinue(long *steps, int auto_quiescent,
                                            uint64_t *write_epoch,
                                            uint64_t *dynamic_epoch) {
    if (!s_frame_return_opcodes)
        return;
    *steps += (long)s_frame_return_opcodes - 1;
    if (auto_quiescent) {
        if (s_frame_return_last_progress)
            *steps = (long)(s_frame_return_opcodes - s_frame_return_last_progress);
        for (unsigned opcode = 0, mask = s_frame_return_progress_mask;
             opcode < s_frame_return_opcodes && mask; ++opcode, mask >>= 1u)
            if (mask & 1u)
                *steps = (long)(s_frame_return_opcodes - opcode - 1u);
        *write_epoch = g_interp_bridge_write_epoch;
        *dynamic_epoch = *lufia2_frame_return_host.dynamic_progress_epoch;
    }
    s_frame_return_opcodes = 0u;
    s_frame_return_progress_mask = 0u;
    s_frame_return_last_progress = 0u;
}

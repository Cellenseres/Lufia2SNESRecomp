#ifndef LUFIA2_SOUND_REPLY_CONTINUATION_H
#define LUFIA2_SOUND_REPLY_CONTINUATION_H

#include "direct_continuation_runtime.h"

bool Lufia2ResumeSoundCommandReply(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

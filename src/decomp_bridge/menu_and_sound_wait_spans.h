#ifndef LUFIA2_MENU_AND_SOUND_WAIT_SPANS_H
#define LUFIA2_MENU_AND_SOUND_WAIT_SPANS_H

#include "cpu_state.h"
#include "snes/interp816.h"

int Lufia2DecompRunMenuWaitPoll(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t deadline);
int Lufia2DecompRunSoundProgressSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t deadline);
int Lufia2DecompRunMusicCacheSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t deadline);

#endif

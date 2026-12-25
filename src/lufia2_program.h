#ifndef LUFIA2_PROGRAM_H
#define LUFIA2_PROGRAM_H

#include <stdbool.h>
#include <stdint.h>

/* The Japanese release has its own code; every other one runs the USA code.
 * The address functions tell where the running program keeps what the USA
 * release has at an address. Code it does not have gives zero. */
#if defined(LUFIA2_HAVE_JAPANESE_PROGRAM)
void Lufia2SelectJapaneseProgram(bool japanese);
bool Lufia2ProgramIsJapanese(void);
uint32_t Lufia2CodeAddress(uint32_t usa);
uint32_t Lufia2RamAddress(uint32_t usa);
#else
static inline void Lufia2SelectJapaneseProgram(bool japanese) { (void)japanese; }
static inline bool Lufia2ProgramIsJapanese(void) { return false; }
static inline uint32_t Lufia2CodeAddress(uint32_t usa) { return usa; }
static inline uint32_t Lufia2RamAddress(uint32_t usa) { return usa; }
#endif

/* The loops that wait for the next frame, or -1. */
static inline int Lufia2FrameWaitSite(uint32_t pc) {
    static const uint32_t usa[] = {0x83900eu, 0x868b4eu, 0x85ec96u, 0x848d4fu, 0x869752u};
    static const uint32_t japan[] = {0x83900eu, 0x8d934eu, 0x85ebf0u, 0x848d48u, 0x8d9f0fu};
    const uint32_t *sites = Lufia2ProgramIsJapanese() ? japan : usa;
    for (int i = 0; i < 5; ++i)
        if (sites[i] == pc)
            return i;
    return -1;
}

#endif

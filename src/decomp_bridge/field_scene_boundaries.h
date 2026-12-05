#ifndef LUFIA2_FIELD_SCENE_BOUNDARIES_H
#define LUFIA2_FIELD_SCENE_BOUNDARIES_H

#include "cpu_state.h"
#include "snes/interp816.h"

static inline bool Lufia2IsFieldFrameBoundaryPage(uint32_t pc) {
    return (pc >> 8) == 0x8380u;
}

static inline bool Lufia2IsFieldActorBoundaryPage(uint32_t pc) {
    return (pc >> 8) == 0x83b3u;
}

static inline bool Lufia2IsSceneRebuildPage(uint32_t pc) {
    return (pc >> 8) == 0x83a8u;
}

int Lufia2DecompRunFieldFrameBoundary(Interp816 *registers, uint32_t pc, uint8_t opcode);
int Lufia2DecompRunFieldActorBoundary(Interp816 *registers, uint32_t pc, uint8_t opcode);
int Lufia2DecompRunSceneRebuildSpan(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode);

#endif

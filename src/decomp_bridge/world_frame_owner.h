#ifndef LUFIA2_DECOMP_WORLD_FRAME_OWNER_H
#define LUFIA2_DECOMP_WORLD_FRAME_OWNER_H

#include <stdbool.h>
#include <stdint.h>
#include "cpu_state.h"

#ifdef __cplusplus
extern "C" {
#endif

static inline bool Lufia2DecompWorldFrameEntry(uint32_t pc) {
#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_TAIL)
    switch (pc) {
    case 0x86925cu:
    case 0x869276u: case 0x869279u: case 0x86927cu:
    case 0x86927fu: case 0x869282u: case 0x869285u:
    case 0x869290u: case 0x869293u: case 0x869296u:
    case 0x869299u: case 0x86929cu:
        return true;
    default:
        return false;
    }
#else
    return pc == 0x86925cu;
#endif
}

RecompReturn Lufia2DecompWorldFrameResumeFrom(
    CpuState *cpu, uint32_t entry, uint32_t *next_pc);
bool Lufia2DecompWorldFrameCanResumeFrom(CpuState *cpu, uint32_t entry);
bool Lufia2DecompWorldFrameCanResume(CpuState *cpu);
RecompReturn Lufia2DecompWorldFrameResume(CpuState *cpu, uint32_t *next_pc);

#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_OWNER)
#include "interp816.h"

typedef enum WorldFrameOwnerFlow {
    WORLD_FRAME_OWNER_DECLINED,
    WORLD_FRAME_OWNER_CONTINUE,
    WORLD_FRAME_OWNER_FINISHED,
} WorldFrameOwnerFlow;

static WorldFrameOwnerFlow RunNativeWorldFrameOwner(
    CpuState *, Interp816 *, uint32_t *, long *, bool, bool, int *);
#endif

#ifdef __cplusplus
}
#endif

#endif

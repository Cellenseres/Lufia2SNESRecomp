#ifndef LUFIA2_NATIVE_WAIT_H
#define LUFIA2_NATIVE_WAIT_H

#include <stdbool.h>
#include <stdint.h>
#include "cpu_state.h"

enum {
    LUFIA2_NATIVE_WAIT_NOT_OWNED,
    LUFIA2_NATIVE_WAIT_STOPPED,
    LUFIA2_NATIVE_WAIT_COMPLETED
};

enum {
    LUFIA2_NATIVE_WAIT_OPCODES,
    LUFIA2_NATIVE_WAIT_HOOK_ENTRIES,
    LUFIA2_NATIVE_WAIT_RESUMES,
    LUFIA2_NATIVE_WAIT_STOPS,
    LUFIA2_NATIVE_WAIT_COMPLETIONS,
    LUFIA2_NATIVE_WAIT_REFUSED,
    LUFIA2_NATIVE_WAIT_BULKS,
    LUFIA2_NATIVE_WAIT_STAT_COUNT
};

bool Lufia2NativeWaitTryHook(CpuState *cpu, uint32_t pc);
bool Lufia2NativeCounterWaitPc(uint32_t pc);
bool Lufia2NativeCounterWaitHookOwned(uint32_t pc, void (*hook)(CpuState *, uint32_t));
bool Lufia2NativeSceneWaitHookOwned(uint32_t pc, void (*hook)(CpuState *, uint32_t));
bool Lufia2DecompMapTransitionPollHookOwned(uint32_t pc, void (*hook)(CpuState *, uint32_t));
void Lufia2NativeFadeWaitHook(CpuState *cpu, uint32_t pc);
/* Called before a frame run; *next is where ordinary execution continues. */
int Lufia2NativeWaitResume(CpuState *cpu, uint32_t pc, uint32_t *next);
void Lufia2NativeWaitStats(uint64_t out[LUFIA2_NATIVE_WAIT_STAT_COUNT]);
#if defined(LUFIA2_NATIVE_WAIT_REFERENCE)
/* Comparison builds: step every poll opcode instead of accounting in bulk. */
void Lufia2NativeWaitSetSingleStep(bool enabled);
#endif

#endif

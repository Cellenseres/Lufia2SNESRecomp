#ifndef LUFIA2_DECOMPRESS_TIMING_H
#define LUFIA2_DECOMPRESS_TIMING_H

#include "cpu_state.h"
#include "snes/interp_bridge.h"

void Lufia2DecompressStepHook(CpuState *cpu, uint32_t entry);
bool Lufia2DecompressStepHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
void Lufia2DecompressReferenceHook(CpuState *cpu, uint32_t entry);
bool Lufia2DecompressReferenceHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

#endif

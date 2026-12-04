#ifndef LUFIA2_MENU_TIMING_HOOKS_H
#define LUFIA2_MENU_TIMING_HOOKS_H

#include "cpu_state.h"
#include "snes/interp_bridge.h"

void Lufia2SelectResumeHook(CpuState *cpu, uint32_t entry);
void Lufia2PrepareCursorPollHook(CpuState *cpu, uint32_t entry);
void Lufia2MenuRectangleStepHook(CpuState *cpu, uint32_t entry);
extern const unsigned lufia2_menu_rectangle_hook_count;
uint32_t Lufia2MenuRectangleHookEntry(unsigned index);
bool Lufia2DecompMenuRectangleHookOwned(uint32_t pc, InterpPreOpcodeHook hook);

#endif

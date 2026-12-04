#ifndef LUFIA2_MENU_INTERACTION_HOOKS_H
#define LUFIA2_MENU_INTERACTION_HOOKS_H

#include "snes/interp_bridge.h"

void Lufia2CursorInputPhaseHook(CpuState *cpu, uint32_t entry);
RecompReturn Lufia2TimedCursorInput(CpuState *cpu);
void Lufia2MemberScreenPhaseHook(CpuState *cpu, uint32_t entry);
RecompReturn Lufia2TimedMemberScreen(CpuState *cpu, uint32_t entry);

#endif

#ifndef LUFIA2_MAIN_MENU_HOOKS_H
#define LUFIA2_MAIN_MENU_HOOKS_H

#include "bridge_call_frame.h"

RecompReturn Lufia2TimedMainMenu(CpuState *cpu, uint32_t entry);
RecompReturn Lufia2TimedCapsuleInventory(CpuState *cpu, bool restore);
RecompReturn Lufia2DispatchMainMenuSelection(CpuState *cpu, const ActorBridgeFrame *frame);
RecompReturn Lufia2TimedMainMenuDispatch(CpuState *cpu, const ActorBridgeFrame *frame);

#endif

#ifndef LUFIA2_SPECIAL_MENU_ENTRIES_H
#define LUFIA2_SPECIAL_MENU_ENTRIES_H

#include "battle_bridge_state.h"
#include "lufia2/decomp.h"
#include "snes/interp_bridge.h"

RecompReturn Lufia2RunSpecialMenuBridge(CpuState *cpu, uint32_t entry,
    Lufia2ExecutionResult (*leaf)(const Lufia2Memory *, Lufia2CpuState *),
    Lufia2ExecutionResult (*parent)(const Lufia2Memory *, Lufia2CpuState *, Lufia2PushedChildCall, void *),
    BattleBridgeWidth width);

#endif

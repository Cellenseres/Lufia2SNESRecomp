#ifndef LUFIA2_MENU_INVENTORY_HOOKS_H
#define LUFIA2_MENU_INVENTORY_HOOKS_H

#include "snes/interp_bridge.h"

bool Lufia2SaveActionHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
void Lufia2SaveActionStepHook(CpuState *cpu, uint32_t entry);
bool Lufia2MenuClearHookOwned(uint32_t pc, InterpPreOpcodeHook hook);
void Lufia2MenuClearStepHook(CpuState *cpu, uint32_t entry);
void Lufia2MenuFadeContinuationHook(CpuState *cpu, uint32_t entry);
void Lufia2InventorySearchHook(CpuState *cpu, uint32_t entry);
void Lufia2EquipmentInventoryStepHook(CpuState *cpu, uint32_t entry);
void Lufia2ItemRecordStepHook(CpuState *cpu, uint32_t entry);

#endif

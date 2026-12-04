#ifndef LUFIA2_CARD_TABLE_HOOKS_H
#define LUFIA2_CARD_TABLE_HOOKS_H

#include "snes/interp_bridge.h"

void Lufia2CardTableHdmaHook(CpuState *cpu, uint32_t pc);
RecompReturn Lufia2TimedCardTableService(CpuState *cpu, unsigned root);
void Lufia2CardTableColumnHook(CpuState *cpu, uint32_t pc);
RecompReturn Lufia2TimedCardTableMotion(CpuState *cpu, unsigned root);
void Lufia2CardTablePanelCopyHook(CpuState *cpu, uint32_t entry);
RecompReturn Lufia2TimedCardTablePanelInput(CpuState *cpu, uint32_t entry);
RecompReturn Lufia2TimedCardTablePanelCopy(CpuState *cpu, uint32_t entry);

#endif

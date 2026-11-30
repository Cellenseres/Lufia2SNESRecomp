#ifndef LUFIA2_NMI_RESUME_H
#define LUFIA2_NMI_RESUME_H

#include <stdint.h>
#include "cpu_state.h"

enum { LUFIA2_INTERRUPT_RESET_HANDOFF = 2 };
bool Lufia2DecompWarmResetActive(void);

void Lufia2DecompInstallNmiHooks(void);
bool Lufia2DecompNmiResumeHookOwned(uint32_t pc, void (*hook)(CpuState *, uint32_t));
bool Lufia2DecompNmiTickReady(const CpuState *cpu);
void Lufia2DecompNmiAccountCycles(CpuState *cpu, unsigned cycles, uint64_t master);
uint8_t Lufia2DecompNmiReadByte(CpuState *cpu, uint32_t address);
void Lufia2DecompNmiWriteByte(CpuState *cpu, uint32_t address, uint8_t value);

#endif

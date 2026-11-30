#pragma once

#include <stdint.h>

struct CpuState;
void Lufia2HoldPlayTime(struct CpuState *cpu, uint32_t pc);

/* Lets the play clock run to 255:59 with three hour digits. */
void Lufia2PlayTimeInstall(void);

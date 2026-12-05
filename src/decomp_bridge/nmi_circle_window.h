#ifndef LUFIA2_NMI_CIRCLE_WINDOW_H
#define LUFIA2_NMI_CIRCLE_WINDOW_H

#include "cpu_state.h"

int Lufia2RunDirectNmiCircleWindow(CpuState *cpu, uint32_t *pc, long *steps);

#endif

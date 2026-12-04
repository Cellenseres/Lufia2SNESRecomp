#ifndef LUFIA2_MENU_LEAF_TIMING_H
#define LUFIA2_MENU_LEAF_TIMING_H

#include "cpu_state.h"

RecompReturn Lufia2TimedMenuLeaf(CpuState *cpu, bool pointer_offset);
RecompReturn Lufia2TimedFixedCursor(CpuState *cpu);

#endif

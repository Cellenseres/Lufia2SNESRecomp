#ifndef LUFIA2_MENU_BRANCH_SPANS_H
#define LUFIA2_MENU_BRANCH_SPANS_H

#include "cpu_state.h"
#include "snes/interp816.h"

int Lufia2DecompRunMenuBranch(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch,
    uint64_t write_epoch, long room, long *tail_steps);

int Lufia2DecompRunMenuComparison(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch,
    uint64_t write_epoch, long room, long *tail_steps);

int Lufia2DecompRunMenuStringRead(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode,
    uint64_t dynamic_epoch, long *tail_steps);

int RunMenuButtonMasks(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, long room, long *tail_steps, bool probe_first);

int RunMenuButtonBoundary(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first);

int Lufia2DecompRunMenuButtons(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, long room, long *tail_steps);

#endif

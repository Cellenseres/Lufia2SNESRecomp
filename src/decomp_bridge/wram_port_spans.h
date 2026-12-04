#ifndef LUFIA2_WRAM_PORT_SPANS_H
#define LUFIA2_WRAM_PORT_SPANS_H

#include "cpu_state.h"
#include "snes/interp816.h"

int Lufia2RunWramPortFill(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, bool probe_first);

int Lufia2DecompRunWramPortFill(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode);

int Lufia2DecompRunBattleWramPort(Interp816 *registers, CpuState *cpu,
    uint32_t pc, uint8_t opcode, uint64_t dynamic_epoch,
    uint64_t write_epoch, long room, long *tail_steps);

int Lufia2DecompRunBattleTilemapClear(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunBattlePalettePortCopy(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

int Lufia2DecompRunBattleTilemapClearFrame(Interp816 *registers, CpuState *cpu, uint32_t pc, uint8_t opcode,
    uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps);

#endif

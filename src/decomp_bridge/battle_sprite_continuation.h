#ifndef LUFIA2_BATTLE_SPRITE_CONTINUATION_H
#define LUFIA2_BATTLE_SPRITE_CONTINUATION_H

#include "native_span_bus.h"
#include "sprite_loop_runtime.h"

bool DirectFieldBoundaryReady(const CpuState *cpu, uint32_t site, unsigned length,
    long steps, long step_cap);
Interp816 DirectFieldRegisters(CpuState *cpu, uint32_t site);
void RunDirectFieldBoundary(CpuState *cpu, Interp816 *registers, uint32_t site,
    uint8_t opcode, unsigned expected_cycles, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch,
    int (*run_boundary)(Interp816 *, uint32_t, uint8_t));
DirectFieldCallFlow RunDirectFieldCall(CpuState *cpu, uint32_t *pc,
    uint32_t target, uint8_t frame_size, long *steps, long step_cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    int (*run_boundary)(Interp816 *, uint32_t, uint8_t));
bool RunDirectSpan(CpuState *cpu, uint32_t *pc, uint8_t opcode, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, DirectSpanRunner span);
bool FinishDirectWait(CpuState *cpu, uint32_t pc, long steps, long step_cap, int *result);

int Lufia2DirectSpriteOwnerCrossed(uint16_t stack_after_return);
int Lufia2DirectSpriteBounceEnabled(void);

bool Lufia2ResumeBattleSpriteRebuild(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeBattleSpriteRecords(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
int Lufia2RunBattlePartyGridFill(Interp816 *registers, CpuState *cpu, uint32_t pc,
    uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch, long *tail_steps, bool probe_first);
bool Lufia2ResumeBattlePartyGridRecords(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2RunBattleTimedTileBlock(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    uint8_t caller_bank, uint16_t saved_return);

static inline void AdvanceSpriteBoundary(CpuState *cpu, Interp816 *registers,
    uint32_t *pc, uint32_t site, uint8_t opcode, unsigned cycles, long *steps,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int (*execute)(Interp816 *, uint32_t, uint8_t)) {
    RunDirectFieldBoundary(cpu, registers, site, opcode, cycles, steps, write_epoch, dynamic_epoch, execute);
    *pc = (uint32_t)registers->k << 16 | registers->pc;
    ++*steps;
}

static inline int RunSpriteDirectCall(Interp816 *registers, uint32_t site, uint8_t opcode,
    uint32_t target, bool long_call) {
    return Lufia2DecompRunDirectCallWithWidths(registers, site, opcode, target, long_call, true, false);
}

#endif

#ifndef LUFIA2_BATTLE_EFFECT_DISPATCH_H
#define LUFIA2_BATTLE_EFFECT_DISPATCH_H

#include "battle_display_continuation.h"
#include "sprite_loop_runtime.h"

typedef struct BattleEffectTailHost {
    bool (*run_span)(CpuState *, uint32_t *, uint8_t, long *,
        uint64_t *, uint64_t *, DirectSpanRunner);
    DirectSpanRunner return_command;
    DirectSpanRunner displacement_setup;
    DirectSpanRunner repeat;
} BattleEffectTailHost;

int Lufia2RunBattleDecelerationVectorCall(Interp816 *registers, uint32_t site, uint8_t opcode);
bool Lufia2RunBattleEffectCommandTail(const BattleEffectTailHost *host, CpuState *cpu,
    uint32_t *pc, long *steps, long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch,
    int *result);
bool Lufia2RunEffectCommand(int (*command_opcode)(Interp816 *, uint32_t, uint8_t),
    CpuState *cpu, uint32_t *pc, long *steps, long cap, uint64_t *write_epoch,
    uint64_t *dynamic_epoch, int *result);
bool Lufia2BattleSlotCommandCallerMatches(const CpuState *cpu, uint32_t pc);
bool Lufia2ResumeBattleSlotCommand(bool (*owns_hook)(uint32_t, InterpPreOpcodeHook),
    BattleDisplayChild run_command, CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);
bool Lufia2ResumeBattleEffectDispatch(CpuState *cpu, uint32_t *pc, long *steps,
    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result);

#endif

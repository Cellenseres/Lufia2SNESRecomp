#ifndef LUFIA2_BATTLE_COUNTER_CONTINUATION_H
#define LUFIA2_BATTLE_COUNTER_CONTINUATION_H

#include "direct_continuation_runtime.h"

static inline bool RunBattleCounterWait(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    bool (*counter_hook)(uint32_t, InterpPreOpcodeHook)) {
    while (*pc == 0x85ec94u || *pc == 0x85ec96u || *pc == 0x85ec98u) {
        if (lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result))
            return true;
        if (!lufia2_direct_continuation_runtime.run_hook(cpu, pc, steps, write_epoch, dynamic_epoch, counter_hook))
            break;
    }
    return false;
}

static inline bool FinishBattleCounterWait(CpuState *cpu, uint32_t *pc, long *steps, long cap,
    uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result,
    bool (*counter_hook)(uint32_t, InterpPreOpcodeHook)) {
    return RunBattleCounterWait(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result, counter_hook) ||
        lufia2_direct_continuation_runtime.finish_wait(cpu, *pc, *steps, cap, result);
}

#endif

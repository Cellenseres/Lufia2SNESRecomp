#ifndef LUFIA2_BATTLE_POPUP_SPAN_SUPPORT_H
#define LUFIA2_BATTLE_POPUP_SPAN_SUPPORT_H

#include "native_span_support.h"

int Lufia2DecompRunBattleTargetPopupsSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
                                                 uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
                                                 unsigned step_budget, long *step_count, const uint64_t *deadline);

int Lufia2DecompRunBattleListedTargetScriptsSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
                                                        uint8_t opcode, uint64_t dynamic_epoch,
                                                        uint64_t write_epoch, unsigned step_budget,
                                                        long *step_count, const uint64_t *deadline);

#endif

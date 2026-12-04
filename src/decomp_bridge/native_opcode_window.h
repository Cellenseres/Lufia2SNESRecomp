#ifndef LUFIA2_NATIVE_OPCODE_WINDOW_H
#define LUFIA2_NATIVE_OPCODE_WINDOW_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Valid only within the SDK's current pre-opcode callback. */
bool Lufia2DecompOpcodeWindowReady(void);

struct CpuState;
bool Lufia2BridgeHdmaMayTransfer(void);
bool Lufia2BridgeTimedStepWindowSupported(const struct CpuState *cpu, uint32_t entry,
    unsigned stack_limit, bool wide_accumulator, unsigned last_position, uint64_t room);
bool Lufia2BridgeOpcodeWindowTimingSupported(const struct CpuState *cpu, uint32_t entry,
    unsigned budget, unsigned stack_limit, bool wide_accumulator);
bool Lufia2BridgeOpcodeWindowSupported(const struct CpuState *cpu, uint32_t entry,
    unsigned budget, unsigned stack_limit, bool wide_accumulator, bool defer_hdma_init);

#ifdef __cplusplus
}
#endif

#endif

#include "native_scheduler.h"

typedef struct BoundaryCpuPolicy {
    int (*read_opcode)(void *memory, uint32_t pc);
    int (*step)(Interp816 *registers);
} BoundaryCpuPolicy;

static int ReadReferenceBoundaryOpcode(void *memory, uint32_t pc) {
    return bridge_bus_read(memory, pc);
}

static const BoundaryCpuPolicy kReferenceBoundaryCpu = {ReadReferenceBoundaryOpcode, interp816_runOpcode};

static int ReadCompiledBoundaryOpcode(void *memory, uint32_t pc) {
    uint8_t opcode;
    const bool compiled = Lufia2FindNativeOpcode(memory, pc, &opcode);
    /* Preserve the physical fetch for timing and open-bus state. */
    (void)bridge_bus_read(memory, pc);
    return compiled ? opcode : -1;
}

/* Idle and interrupt states return before fetching an instruction. */
static bool BoundarySkipsInstruction(const Interp816 *registers) {
    const bool interrupt = registers->nmiWanted || (registers->irqWanted && !registers->i);
    const bool idle = registers->stopped || (registers->waiting && !registers->irqWanted);
    return interrupt || idle;
}

static int StepCompiledBoundary(Interp816 *registers) {
    const uint32_t pc = (uint32_t)registers->k << 16 | registers->pc;
    uint8_t opcode;
    if (Lufia2FindNativeOpcode(registers->mem, pc, &opcode))
        return Lufia2RunCompiledInstruction(registers, opcode);

    if (BoundarySkipsInstruction(registers))
        return Lufia2RunCompiledInstruction(registers, 0u);
    return -1;
}

static const BoundaryCpuPolicy kCompiledBoundaryCpu = {ReadCompiledBoundaryOpcode, StepCompiledBoundary};

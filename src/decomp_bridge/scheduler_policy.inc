#include "native_scheduler.h"

typedef struct BoundaryCpuPolicy {
    Interp816ReadHandler read_opcode;
    int (*step)(Interp816 *registers);
} BoundaryCpuPolicy;

static const BoundaryCpuPolicy kReferenceBoundaryCpu = {bridge_bus_read, interp816_runOpcode};

static uint8_t ReadCompiledBoundaryOpcode(void *memory, uint32_t pc) {
    uint8_t opcode;
    const bool compiled = Lufia2FindNativeOpcode(memory, pc, &opcode);
    /* Preserve the physical fetch for timing and open-bus state. */
    const uint8_t fetched = bridge_bus_read(memory, pc);
    return compiled ? opcode : fetched;
}

static int StepCompiledBoundary(Interp816 *registers) {
    const uint32_t pc = (uint32_t)registers->k << 16 | registers->pc;
    uint8_t opcode;
    if (Lufia2FindNativeOpcode(registers->mem, pc, &opcode))
        return Lufia2RunCompiledInstruction(registers, opcode);

    const bool interrupt = registers->nmiWanted || (registers->irqWanted && !registers->i);
    const bool idle = registers->stopped || (registers->waiting && !registers->irqWanted);
    /* Idle and interrupt states return before fetching an instruction. */
    if (interrupt || idle)
        return Lufia2RunCompiledInstruction(registers, 0u);
    return kReferenceBoundaryCpu.step(registers);
}

static const BoundaryCpuPolicy kCompiledBoundaryCpu = {ReadCompiledBoundaryOpcode, StepCompiledBoundary};

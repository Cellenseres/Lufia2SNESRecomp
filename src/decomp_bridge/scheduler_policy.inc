#include "native_scheduler.h"

typedef struct BoundaryCpuPolicy {
    Interp816ReadHandler read_opcode;
    int (*step)(Interp816 *registers);
} BoundaryCpuPolicy;

static const BoundaryCpuPolicy kReferenceBoundaryCpu = {bridge_bus_read, interp816_runOpcode};

static uint8_t ReadCompiledBoundaryOpcode(void *memory, uint32_t pc) {
    const uint8_t opcode = Lufia2NativeDispatchOpcode(memory, pc);
    /* Preserve the physical fetch for timing and open-bus state. */
    const uint8_t fetched = bridge_bus_read(memory, pc);
    return opcode ? opcode : fetched;
}

static int StepCompiledBoundary(Interp816 *registers) {
    const uint32_t pc = (uint32_t)registers->k << 16 | registers->pc;
    const uint8_t opcode = Lufia2NativeDispatchOpcode(registers->mem, pc);
    if (!opcode)
        return kReferenceBoundaryCpu.step(registers);
    return Lufia2RunCompiledInstruction(registers, opcode);
}

static const BoundaryCpuPolicy kCompiledBoundaryCpu = {ReadCompiledBoundaryOpcode, StepCompiledBoundary};

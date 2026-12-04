#ifndef LUFIA2_BOUNDARY_OPCODE_H
#define LUFIA2_BOUNDARY_OPCODE_H

#include "snes/interp816.h"

static inline bool BoundarySkipsInstruction(const Interp816 *registers) {
    const bool interrupt = registers->nmiWanted || (registers->irqWanted && !registers->i);
    const bool idle = registers->stopped || (registers->waiting && !registers->irqWanted);
    return interrupt || idle;
}

#endif
